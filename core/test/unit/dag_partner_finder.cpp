#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_partner_finder.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using cuts_t = std::deque<wired_cut>;
using bits_t = std::vector<bool>;
using definition_t = std::shared_ptr<const function_definition>;

struct MockGetCuts {
    MOCK_METHOD(const cuts_t&, get_cuts, (size_t), (const));
};
struct MockSetCuts {
    MOCK_METHOD(void, set_cuts, (size_t, cuts_t));
};
struct MockHasNode {
    MOCK_METHOD(bool, has_node, (node_id), (const));
};
struct MockWalkNodes {
    MOCK_METHOD(dag_walk, walk_nodes, (const expression&, node_id, const std::unordered_set<node_id>&, size_t),
                (const));
};
struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&), (const));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&), (const));
};
struct MockCopyCut {
    MOCK_METHOD(copied_cut, copy_cut, (const cut&, const cut_region&, const function_signature&, std::string),
                (const));
};
struct MockEvaluatePlainly {
    MOCK_METHOD(std::vector<bits_t>, evaluate, (const expression&, const columns&), (const));
};

struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
// What the copy of the kept cut rooted at `root` gives on the input columns of some rows: the plain evaluator asks it
// for each copy it evaluates, so a test sees which copies are evaluated on which rows.
struct MockCallCopy {
    MOCK_METHOD(bits_t, call_copy, (node_id root, const columns& inputs));
};

using finder_t = dag_partner_finder<NiceMock<MockGetCuts>, NiceMock<MockSetCuts>, NiceMock<MockHasNode>,
                                    NiceMock<MockWalkNodes>, NiceMock<MockFindRegion>, NiceMock<MockFindSignature>,
                                    NiceMock<MockCopyCut>, NiceMock<MockMakeName>, NiceMock<MockEvaluatePlainly>>;

// The first cut is rooted at 1, with interior {1, 2, 3}, the edge 4 and two inputs, a and b. It has three cut rows,
// each an evaluation of two data rows, and it gives !a && b on each:
//
//   `first_seen`:  a (0 0), b (0 1) → (0 1)
//   `second_seen`: a (0 0), b (1 0) → (1 0)
//   `third_seen`:  a (0 1), b (0 1) → (0 0)
//
// No data row is (1, 0). The index keeps `near` (rooted at 10, edge 12), `mid` (rooted at 20, edge
// 22) and `far` (rooted at 30, edge 32) with two inputs, in that order, each wired in order (`in_order`; `swapped`
// hands a copy's first param the second input and its second param the first). By default every node is listed, each
// kept cut's region is its root and one more node with its frontier as edges, its signature takes two inputs, and its
// copy calls `call_copy` with its root, which gives !a && b on every data row. Names are "name". Every node of the
// model is a call with children, so no node two cuts share is a leaf, and a walk from a kept cut's root meets every
// node of its frontier.
struct DagPartnerFinderTest : public ::testing::Test {
    NiceMock<MockGetCuts> get_cuts;
    NiceMock<MockSetCuts> set_cuts;
    NiceMock<MockHasNode> has_node;
    NiceMock<MockWalkNodes> walk_nodes;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockEvaluatePlainly> evaluate_plainly;
    NiceMock<MockCallCopy> call_copy;
    // A first block of two data rows: every row below is two data rows long, so each copy is called on it whole.
    finder_t sut{get_cuts, set_cuts, has_node, walk_nodes, find_region, find_signature,
                 copy_cut, make_name, evaluate_plainly, 2};
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});

    columns first_seen = make_columns({false, false}, {false, true});
    columns second_seen = make_columns({false, false}, {true, false});
    columns third_seen = make_columns({false, true}, {false, true});
    expression model{.parameter_count = 2, .roots = {1}, .nodes = {}};
    cut first{.expression = &model, .root = 1, .frontier = {4}};
    traced_cut traced{.cut = first,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 2},
                      .rows = {make_row(first_seen, {false, true}), make_row(second_seen, {true, false}),
                               make_row(third_seen, {false, false})}};
    cut near{.expression = &model, .root = 10, .frontier = {12}};
    cut mid{.expression = &model, .root = 20, .frontier = {22}};
    cut far{.expression = &model, .root = 30, .frontier = {32}};
    cuts_t kept{in_order(near), in_order(mid), in_order(far)};
    function_signature signature{.parameter_count = 2};

    static columns make_columns(bits_t first_input, bits_t second_input) {
        return columns{.row_count = 2, .bits = {std::move(first_input), std::move(second_input)}};
    }
    // The input columns of `seen` as the swapped wiring hands them.
    static columns swap_columns(const columns& seen) { return make_columns(seen.bits[1], seen.bits[0]); }
    static cut_row make_row(columns inputs, bits_t output) {
        return cut_row{.evaluation = nullptr,
                       .trace_record = nullptr,
                       .seen = example_columns{.inputs = std::move(inputs), .output = std::move(output)},
                       .interior_steps = 1};
    }
    // What a function of two inputs gives on every data row of `inputs`: the bit of `table` at a + 2b, so (0 0 1 0) is
    // !a && b.
    static bits_t apply_table(const columns& inputs, bits_t table) {
        bits_t outputs;
        for (size_t row = 0; row < inputs.row_count; ++row)
            outputs.push_back(table[(inputs.bits[0][row] ? 1 : 0) + (inputs.bits[1][row] ? 2 : 0)]);
        return outputs;
    }
    static cut_region region_of(const cut& indexed) {
        return cut_region{.interior = {indexed.root, indexed.root + 1}, .edges = indexed.frontier,
                          .reads_arguments = true};
    }
    static wired_cut in_order(const cut& indexed) {
        return wired_cut{.cut = indexed, .wiring = {0, 1}};
    }
    static wired_cut swapped(const cut& indexed) {
        return wired_cut{.cut = indexed, .wiring = {1, 0}};
    }
    copied_cut make_copy(const cut& indexed) {
        const node_id root = indexed.root;
        const definition_t helper = std::make_shared<const function_definition>(function_definition{
            .name = "copy",
            .parameter_count = 2,
            .callable = {},
            .expression =
                std::make_shared<expression>(expression{.parameter_count = 2, .roots = {root}, .nodes = {}})});
        return copied_cut{.helper = helper, .copied = {}, .edge_params = {}};
    }

    void SetUp() override {
        for (node_id id = 1; id < 40; ++id)
            model.nodes.emplace(id, node{.content = node::call{.definition = g, .children = {0}}});
        ON_CALL(walk_nodes, walk_nodes(_, _, _, _))
            .WillByDefault([](const expression&, node_id root, const std::unordered_set<node_id>& stops, size_t) {
                return dag_walk{.inside = {root}, .stopped = std::vector<node_id>(stops.begin(), stops.end())};
            });
        // A test that expects some calls lets every other call through.
        EXPECT_CALL(has_node, has_node(_)).Times(AnyNumber());
        EXPECT_CALL(find_region, find_region(_)).Times(AnyNumber());
        EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(AnyNumber());
        EXPECT_CALL(call_copy, call_copy(_, _)).Times(AnyNumber());
        ON_CALL(get_cuts, get_cuts(_)).WillByDefault(ReturnRef(kept));
        ON_CALL(has_node, has_node(_)).WillByDefault(Return(true));
        ON_CALL(find_region, find_region(_)).WillByDefault([](const cut& indexed) { return region_of(indexed); });
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(copy_cut, copy_cut(_, _, _, _))
            .WillByDefault([this](const cut& indexed, const cut_region&, const function_signature&, std::string) {
                return make_copy(indexed);
            });
        ON_CALL(call_copy, call_copy(_, _)).WillByDefault([](node_id, const columns& inputs) {
            return apply_table(inputs, {false, false, true, false});
        });
        ON_CALL(make_name, make_name()).WillByDefault(Return("name"));
        ON_CALL(evaluate_plainly, evaluate(_, _)).WillByDefault([this](const expression& e, const columns& arguments) {
            return std::vector<bits_t>{call_copy.call_copy(e.roots.front(), arguments)};
        });
    }
};

}

TEST_F(DagPartnerFinderTest, TheCutsKeptWithAsManyInputsAsTheFirstAreLookedUp) {
    traced.signature.parameter_count = 3;
    const cuts_t none;
    EXPECT_CALL(get_cuts, get_cuts(3u)).WillOnce(ReturnRef(none));
    sut.find_partner(traced);
}

TEST_F(DagPartnerFinderTest, NoCutKeptFindsNoneAndWritesBackNothing) {
    kept.clear();
    EXPECT_CALL(set_cuts, set_cuts(2u, cuts_t{}));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, TheFirstKeptCutAgreeingOnEveryRowIsFoundAndTakenOutOfTheIndex) {
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, AKeptCutWhoseRootLeftTheModelIsDroppedUncopiedAndTheNextFound) {
    ON_CALL(has_node, has_node(10)).WillByDefault(Return(false));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutWhoseFrontierNodeLeftTheModelIsDropped) {
    ON_CALL(has_node, has_node(12)).WillByDefault(Return(false));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, EveryKeptCutHavingLeftTheModelFindsNoneAndEmptiesTheIndex) {
    ON_CALL(has_node, has_node(_)).WillByDefault(Return(false));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, cuts_t{}));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, AKeptCutWhoseSignatureChangedIsDroppedUncopied) {
    ON_CALL(find_signature, find_signature(near, _)).WillByDefault(Return(function_signature{.parameter_count = 3}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutSharingAnInteriorNodeWithTheFirstIsKeptUncopiedAndUntried) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutWithTheFirstsRootAmongItsEdgesIsKeptUntried) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 11}, .edges = {12, 1}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutRootedAtAnEdgeOfTheFirstIsKeptUntried) {
    near.root = 4;
    kept = {in_order(near)};
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, TheFirstCutKeptInTheIndexIsNeverItsOwnPartner) {
    kept = {in_order(first), in_order(mid)};
    ON_CALL(find_region, find_region(first)).WillByDefault(Return(traced.region));
    EXPECT_CALL(copy_cut, copy_cut(first, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(first)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutIsCopiedWithItsRegionAndSignatureUnderANewName) {
    kept = {in_order(near)};
    const cut_region near_region = region_of(near);
    EXPECT_CALL(find_region, find_region(near)).WillOnce(Return(near_region));
    EXPECT_CALL(find_signature, find_signature(near, near_region)).WillOnce(Return(signature));
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("fresh"));
    EXPECT_CALL(copy_cut, copy_cut(near, near_region, signature, std::string("fresh")))
        .WillOnce(Return(make_copy(near)));
    sut.find_partner(traced);
}

TEST_F(DagPartnerFinderTest, EveryKeptCutIsCopiedBeforeAnyRowIsTried) {
    InSequence order;
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).WillOnce(Return(make_copy(near)));
    EXPECT_CALL(copy_cut, copy_cut(mid, _, _, _)).WillOnce(Return(make_copy(mid)));
    EXPECT_CALL(copy_cut, copy_cut(far, _, _, _)).WillOnce(Return(make_copy(far)));
    EXPECT_CALL(call_copy, call_copy(_, _)).Times(AnyNumber());
    sut.find_partner(traced);
}

TEST_F(DagPartnerFinderTest, EachCopyIsCalledOnceOnEachRowsWholeInputColumns) {
    kept = {in_order(near)};
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, first_seen)).WillOnce(Return(bits_t{false, true}));
    EXPECT_CALL(call_copy, call_copy(10, second_seen)).WillOnce(Return(bits_t{true, false}));
    EXPECT_CALL(call_copy, call_copy(10, third_seen)).WillOnce(Return(bits_t{false, false}));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, TheRowsAreGoneThroughOneByOneEachTryingEveryCopyLeft) {
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, first_seen)).WillOnce(Return(bits_t{false, true}));
    EXPECT_CALL(call_copy, call_copy(20, first_seen)).WillOnce(Return(bits_t{false, true}));
    EXPECT_CALL(call_copy, call_copy(30, first_seen)).WillOnce(Return(bits_t{false, true}));
    EXPECT_CALL(call_copy, call_copy(10, second_seen)).WillOnce(Return(bits_t{true, false}));
    EXPECT_CALL(call_copy, call_copy(20, second_seen)).WillOnce(Return(bits_t{true, false}));
    EXPECT_CALL(call_copy, call_copy(30, second_seen)).WillOnce(Return(bits_t{true, false}));
    EXPECT_CALL(call_copy, call_copy(10, third_seen)).WillOnce(Return(bits_t{false, false}));
    EXPECT_CALL(call_copy, call_copy(20, third_seen)).WillOnce(Return(bits_t{false, false}));
    EXPECT_CALL(call_copy, call_copy(30, third_seen)).WillOnce(Return(bits_t{false, false}));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, ACopyAgreeingOnOnlySomeDataRowsOfARowIsDroppedThere) {
    // near gives the first row's first data row right and its second wrong.
    ON_CALL(call_copy, call_copy(10, first_seen)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(call_copy, call_copy(10, first_seen)).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, second_seen)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyGettingOnlyTheFirstDataRowOfARowWrongIsDropped) {
    ON_CALL(call_copy, call_copy(10, second_seen)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyRejectedByTheFirstRowIsNeverCalledOnALaterRow) {
    ON_CALL(call_copy, call_copy(10, first_seen)).WillByDefault(Return(bits_t{true, true}));
    EXPECT_CALL(call_copy, call_copy(10, first_seen)).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, second_seen)).Times(0);
    EXPECT_CALL(call_copy, call_copy(10, third_seen)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyRejectedByAMiddleRowIsNeverCalledOnTheLastRow) {
    ON_CALL(call_copy, call_copy(10, second_seen)).WillByDefault(Return(bits_t{true, true}));
    EXPECT_CALL(call_copy, call_copy(10, first_seen)).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, second_seen)).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, third_seen)).Times(0);
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyAgreeingOnEveryRowButTheLastIsNotFound) {
    ON_CALL(call_copy, call_copy(10, third_seen)).WillByDefault(Return(bits_t{false, true}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, OnceNoCopyIsLeftTheLaterRowsAreNotTried) {
    // The first row rejects near and mid, the second far: the third row is never tried.
    ON_CALL(call_copy, call_copy(10, first_seen)).WillByDefault(Return(bits_t{true, true}));
    ON_CALL(call_copy, call_copy(20, first_seen)).WillByDefault(Return(bits_t{true, true}));
    ON_CALL(call_copy, call_copy(30, second_seen)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(1);
    EXPECT_CALL(call_copy, call_copy(20, _)).Times(1);
    EXPECT_CALL(call_copy, call_copy(30, _)).Times(2);
    EXPECT_CALL(call_copy, call_copy(_, third_seen)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid), in_order(far)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, KeptCutsDisagreeingWithTheRowsStayInTheIndex) {
    ON_CALL(call_copy, call_copy(_, _)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid), in_order(far)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, ACopyGivingTooFewBitsDisagrees) {
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault(Return(bits_t{false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AmongSeveralSurvivorsTheFirstInTheIndexIsFound) {
    // near disagrees on the second row; mid and far agree on every row, and mid comes first.
    ON_CALL(call_copy, call_copy(10, second_seen)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyThatFailsToEvaluateDisagreesAndIsNotCalledAgain) {
    ON_CALL(call_copy, call_copy(10, first_seen)).WillByDefault([](node_id, const columns&) -> bits_t {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
    });
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(1);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutDifferingFromTheFirstOnlyOffItsRowsIsFound) {
    // near gives a || b and mid gives b: each differs from !a && b on (1, 1), the last row's second data row. far
    // gives a ^ b: it differs from !a && b only on (1, 0), which no data row holds, so it is found.
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const columns& inputs) {
        return apply_table(inputs, {false, true, true, true});
    });
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault([](node_id, const columns& inputs) {
        return apply_table(inputs, {false, false, true, true});
    });
    ON_CALL(call_copy, call_copy(30, _)).WillByDefault([](node_id, const columns& inputs) {
        return apply_table(inputs, {false, true, true, false});
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(far)));
}

TEST_F(DagPartnerFinderTest, AFirstCutSeeingNoRowsTakesTheFirstCopy) {
    traced.rows.clear();
    EXPECT_CALL(call_copy, call_copy(_, _)).Times(0);
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, TheIndexIsWrittenBackOnceAfterEveryRowIsTried) {
    kept = {in_order(near)};
    InSequence order;
    EXPECT_CALL(get_cuts, get_cuts(2u)).WillOnce(ReturnRef(kept));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).WillOnce(Return(make_copy(near)));
    EXPECT_CALL(call_copy, call_copy(10, third_seen)).WillOnce(Return(bits_t{false, false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, _)).Times(1);
    sut.find_partner(traced);
}

TEST_F(DagPartnerFinderTest, EachCopyIsCalledOnTheRowsInputColumnsAsItsWiringHandsThem) {
    kept = {swapped(near)};
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, swap_columns(first_seen))).WillOnce(Return(bits_t{false, true}));
    EXPECT_CALL(call_copy, call_copy(10, swap_columns(second_seen))).WillOnce(Return(bits_t{true, false}));
    EXPECT_CALL(call_copy, call_copy(10, swap_columns(third_seen))).WillOnce(Return(bits_t{false, false}));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(DagPartnerFinderTest, AWiringThatHandsOneInputTwiceGivesTheCopyThatColumnTwice) {
    kept = {wired_cut{.cut = near, .wiring = {1, 1}}};
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, make_columns(first_seen.bits[1], first_seen.bits[1])))
        .WillOnce(Return(bits_t{false, true}));
    EXPECT_CALL(call_copy, call_copy(10, make_columns(second_seen.bits[1], second_seen.bits[1])))
        .WillOnce(Return(bits_t{true, false}));
    EXPECT_CALL(call_copy, call_copy(10, make_columns(third_seen.bits[1], third_seen.bits[1])))
        .WillOnce(Return(bits_t{false, false}));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(wired_cut{.cut = near, .wiring = {1, 1}}));
}

TEST_F(DagPartnerFinderTest, AKeptCutWithSeveralEntriesIsLookedAtAndCopiedOnce) {
    kept = {in_order(near), swapped(near), in_order(mid), swapped(near)};
    EXPECT_CALL(find_signature, find_signature(_, _)).Times(AnyNumber());
    EXPECT_CALL(has_node, has_node(10)).Times(1);
    EXPECT_CALL(find_region, find_region(near)).Times(1);
    EXPECT_CALL(find_signature, find_signature(near, _)).Times(1);
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).WillOnce(Return(make_copy(near)));
    EXPECT_CALL(copy_cut, copy_cut(mid, _, _, _)).WillOnce(Return(make_copy(mid)));
    sut.find_partner(traced);
}

TEST_F(DagPartnerFinderTest, AnEntryWhoseWiringSwapsTheInputsIsFoundAndAllItsCutsEntriesTakenOut) {
    // near gives a && !b: wired in order it disagrees on the first row; swapped it gives !a && b, as the first cut.
    // mid gives false and disagrees either way.
    kept = {in_order(near), swapped(near), in_order(mid), swapped(mid)};
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const columns& inputs) {
        return apply_table(inputs, {false, true, false, false});
    });
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid), swapped(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(DagPartnerFinderTest, AmongSeveralSurvivingWiringsTheFrontmostEntryIsFound) {
    // near gives a ^ b, which agrees with every row wired either way.
    kept = {swapped(near), in_order(mid), in_order(near)};
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const columns& inputs) {
        return apply_table(inputs, {false, true, true, false});
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(DagPartnerFinderTest, AKeptCutThatLeftTheModelIsDroppedWithEveryEntry) {
    kept = {in_order(near), swapped(mid), swapped(near), in_order(far)};
    ON_CALL(has_node, has_node(10)).WillByDefault(Return(false));
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault(Return(bits_t{false, false}));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{swapped(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(far)));
}

TEST_F(DagPartnerFinderTest, AnOverlappingKeptCutKeepsEveryEntryUntried) {
    kept = {in_order(near), swapped(near), in_order(mid)};
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), swapped(near)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutWhoseFrontierIsNoLongerAllUnderItsRootIsDroppedUncopied) {
    ON_CALL(walk_nodes, walk_nodes(_, 10, _, _)).WillByDefault(Return(dag_walk{.inside = {10, 11}, .stopped = {}}));
    EXPECT_CALL(walk_nodes, walk_nodes(_, _, _, _)).Times(AnyNumber());
    EXPECT_CALL(walk_nodes, walk_nodes(::testing::Ref(model), 10, std::unordered_set<node_id>{12}, _));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutSharingOnlyAParamWithTheFirstMayBeItsPartner) {
    model.nodes.at(3) = node{.content = node::param{.index = 0}};
    kept = {in_order(near)};
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, AKeptCutSharingOnlyACallWithNoChildrenWithTheFirstMayBeItsPartner) {
    model.nodes.at(3) = node{.content = node::call{.definition = g, .children = {}}};
    kept = {in_order(near)};
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, ACopyIsCalledOnARowsDataRowsInBlocksEachTwiceAsLongAsTheLast) {
    finder_t blocked{get_cuts, set_cuts, has_node, walk_nodes, find_region, find_signature,
                     copy_cut, make_name, evaluate_plainly, 1};
    kept = {in_order(near)};
    const columns seen{.row_count = 4, .bits = {{false, true, false, true}, {true, true, false, false}}};
    traced.rows = {make_row(seen, {true, false, false, false})};
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, (columns{.row_count = 1, .bits = {{false}, {true}}})))
        .WillOnce(Return(bits_t{true}));
    EXPECT_CALL(call_copy, call_copy(10, (columns{.row_count = 2, .bits = {{true, false}, {true, false}}})))
        .WillOnce(Return(bits_t{false, false}));
    EXPECT_CALL(call_copy, call_copy(10, (columns{.row_count = 1, .bits = {{true}, {false}}})))
        .WillOnce(Return(bits_t{false}));
    EXPECT_EQ(blocked.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, ACopyWrongOnAnEarlyBlockIsNeverCalledOnTheLaterOnes) {
    finder_t blocked{get_cuts, set_cuts, has_node, walk_nodes, find_region, find_signature,
                     copy_cut, make_name, evaluate_plainly, 1};
    kept = {in_order(near)};
    traced.rows = {make_row(first_seen, {false, true})};
    const columns first_block{.row_count = 1, .bits = {{false}, {false}}};
    const columns second_block{.row_count = 1, .bits = {{false}, {true}}};
    EXPECT_CALL(call_copy, call_copy(10, first_block)).WillOnce(Return(bits_t{true}));
    EXPECT_CALL(call_copy, call_copy(10, second_block)).Times(0);
    EXPECT_EQ(blocked.find_partner(traced), std::nullopt);
}

TEST_F(DagPartnerFinderTest, ACopyRightOnEveryBlockButTheLastIsNotFound) {
    finder_t blocked{get_cuts, set_cuts, has_node, walk_nodes, find_region, find_signature,
                     copy_cut, make_name, evaluate_plainly, 1};
    kept = {in_order(near)};
    traced.rows = {make_row(first_seen, {false, true})};
    const columns first_block{.row_count = 1, .bits = {{false}, {false}}};
    const columns second_block{.row_count = 1, .bits = {{false}, {true}}};
    EXPECT_CALL(call_copy, call_copy(10, first_block)).WillOnce(Return(bits_t{false}));
    EXPECT_CALL(call_copy, call_copy(10, second_block)).WillOnce(Return(bits_t{false}));
    EXPECT_EQ(blocked.find_partner(traced), std::nullopt);
}

TEST_F(DagPartnerFinderTest, ARowNoLongerThanTheFirstBlockIsCalledWholeOnce) {
    finder_t blocked{get_cuts, set_cuts, has_node, walk_nodes, find_region, find_signature,
                     copy_cut, make_name, evaluate_plainly, 3};
    kept = {in_order(near)};
    traced.rows = {make_row(first_seen, {false, true})};
    EXPECT_CALL(call_copy, call_copy(10, first_seen)).WillOnce(Return(bits_t{false, true}));
    EXPECT_EQ(blocked.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}
