#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/dag_partner_finder.hpp"
#include "value_objects/bit_column.hpp"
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
    MOCK_METHOD(bits_t, evaluate, (const expression&, const bits_t&), (const));
};

struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
// What the copy of the kept cut rooted at `root` gives on the inputs of one data row: the plain evaluator asks it for
// each copy it evaluates, so a test sees which copies are evaluated on which data rows, in order.
struct MockCallCopy {
    MOCK_METHOD(bool, call_copy, (node_id root, const bits_t& inputs));
};

using finder_t = dag_partner_finder<NiceMock<MockGetCuts>, NiceMock<MockSetCuts>, NiceMock<MockHasNode>,
                                    NiceMock<MockWalkNodes>, NiceMock<MockFindRegion>, NiceMock<MockFindSignature>,
                                    NiceMock<MockCopyCut>, NiceMock<MockMakeName>, NiceMock<MockEvaluatePlainly>,
                                    NiceMock<MockReadBit>>;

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
// copy is evaluated, one data row at a time, by `call_copy` with its root, which gives !a && b. Names are "name".
// Every node of the model is a call with children, so no node two cuts share is a leaf, and a walk from a kept cut's
// root meets every node of its frontier. The bit reader reads each bit for real.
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
    NiceMock<MockReadBit> read_bit;
    NiceMock<MockCallCopy> call_copy;
    finder_t sut{get_cuts, set_cuts, has_node, walk_nodes, find_region, find_signature,
                 copy_cut, make_name, evaluate_plainly, read_bit};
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
        return columns{.row_count = 2, .bits = {bit_column::pack(first_input), bit_column::pack(second_input)}};
    }
    // The input columns of `seen` as the swapped wiring hands them.
    static columns swap_columns(const columns& seen) {
        return columns{.row_count = seen.row_count, .bits = {seen.bits[1], seen.bits[0]}};
    }
    static cut_row make_row(columns inputs, bits_t output) {
        return cut_row{.evaluation = nullptr,
                       .trace_record = nullptr,
                       .seen = example_columns{.inputs = std::move(inputs), .output = bit_column::pack(output)},
                       .interior_steps = 1};
    }
    // What a function of two inputs gives on the data row (a, b): the bit of `table` at a + 2b, so (0 0 1 0) is
    // !a && b.
    static bool apply_table(const bits_t& inputs, const bits_t& table) {
        return table[(inputs[0] ? 1 : 0) + (inputs[1] ? 2 : 0)];
    }
    // The inputs of data row `row` of `seen`, in order.
    static bits_t data_row(const columns& seen, size_t row) {
        const bit_reader reader;
        return bits_t{reader.read_bit(seen.bits[0], row), reader.read_bit(seen.bits[1], row)};
    }
    static bits_t data_row_of(const cut_row& row, size_t data_row) {
        const bit_reader reader;
        return bits_t{reader.read_bit(row.seen.inputs.bits[0], data_row),
                      reader.read_bit(row.seen.inputs.bits[1], data_row)};
    }
    // Expects `root`'s copy to be evaluated on every data row of every row of `traced`, in order, each with the inputs
    // `wiring` hands it, and to give the row's output there.
    void expect_every_data_row(node_id root, const std::vector<size_t>& wiring) {
        const bit_reader reader;
        for (const cut_row& row : traced.rows)
            for (size_t data_row = 0; data_row < row.seen.inputs.row_count; ++data_row) {
                const bits_t wired{reader.read_bit(row.seen.inputs.bits[wiring[0]], data_row),
                                   reader.read_bit(row.seen.inputs.bits[wiring[1]], data_row)};
                EXPECT_CALL(call_copy, call_copy(root, wired))
                    .WillOnce(Return(reader.read_bit(row.seen.output, data_row)));
            }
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
        ON_CALL(call_copy, call_copy(_, _)).WillByDefault([](node_id, const bits_t& inputs) {
            return apply_table(inputs, {false, false, true, false});
        });
        ON_CALL(make_name, make_name()).WillByDefault(Return("name"));
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
        });
        ON_CALL(evaluate_plainly, evaluate(_, _)).WillByDefault([this](const expression& e, const bits_t& arguments) {
            return bits_t{call_copy.call_copy(e.roots.front(), arguments)};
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

TEST_F(DagPartnerFinderTest, EachCopyIsEvaluatedOnEachDataRowOfEachRowInTurn) {
    kept = {in_order(near)};
    InSequence order;
    expect_every_data_row(10, {0, 1});
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, TheRowsAreGoneThroughOneByOneEachTryingEveryCopyLeftOnAllItsDataRows) {
    InSequence order;
    const bit_reader reader;
    for (const cut_row& row : traced.rows)
        for (const node_id root : {10, 20, 30})
            for (size_t data_row = 0; data_row < 2; ++data_row)
                EXPECT_CALL(call_copy, call_copy(root, data_row_of(row, data_row)))
                    .WillOnce(Return(reader.read_bit(row.seen.output, data_row)));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(DagPartnerFinderTest, ACopyWrongOnTheFirstDataRowIsEvaluatedOnNoOther) {
    EXPECT_CALL(call_copy, call_copy(10, _)).WillOnce(Return(true));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyRightOnARowsFirstDataRowAndWrongOnItsSecondIsDroppedThere) {
    EXPECT_CALL(call_copy, call_copy(10, _)).WillOnce(Return(false)).WillOnce(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyRejectedByAMiddleRowsFirstDataRowIsNeverEvaluatedOnTheRest) {
    EXPECT_CALL(call_copy, call_copy(10, _)).WillOnce(Return(false)).WillOnce(Return(true)).WillOnce(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyRejectedByAMiddleRowsSecondDataRowIsNeverEvaluatedOnTheLastRow) {
    EXPECT_CALL(call_copy, call_copy(10, _))
        .WillOnce(Return(false))
        .WillOnce(Return(true))
        .WillOnce(Return(true))
        .WillOnce(Return(true));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyRightOnEveryDataRowButTheLastIsNotFound) {
    EXPECT_CALL(call_copy, call_copy(10, _))
        .WillOnce(Return(false))
        .WillOnce(Return(true))
        .WillOnce(Return(true))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(true));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, OnceNoCopyIsLeftTheLaterRowsAreNotTried) {
    // The first data row rejects near and mid; far is right on the first row and wrong on the second's first data
    // row, so the third row is never tried.
    EXPECT_CALL(call_copy, call_copy(10, _)).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(20, _)).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(30, _)).WillOnce(Return(false)).WillOnce(Return(true)).WillOnce(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid), in_order(far)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, KeptCutsDisagreeingWithTheRowsStayInTheIndex) {
    ON_CALL(call_copy, call_copy(_, _)).WillByDefault(Return(true));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid), in_order(far)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(DagPartnerFinderTest, ACopyGivingNoBitDisagrees) {
    ON_CALL(evaluate_plainly, evaluate(_, _)).WillByDefault([this](const expression& e, const bits_t& arguments) {
        if (e.roots.front() == 10) return bits_t{};
        return bits_t{call_copy.call_copy(e.roots.front(), arguments)};
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AmongSeveralSurvivorsTheFirstInTheIndexIsFound) {
    // near is wrong on the second row's first data row; mid and far are right on every data row, and mid comes first.
    EXPECT_CALL(call_copy, call_copy(10, _)).WillOnce(Return(false)).WillOnce(Return(true)).WillOnce(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, ACopyThatFailsToEvaluateDisagreesAndIsNotEvaluatedAgain) {
    EXPECT_CALL(call_copy, call_copy(10, _)).WillOnce([](node_id, const bits_t&) -> bool {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(DagPartnerFinderTest, AKeptCutDifferingFromTheFirstOnlyOffItsRowsIsFound) {
    // near gives a || b and mid gives b: each differs from !a && b on (1, 1), the last row's second data row. far
    // gives a ^ b: it differs from !a && b only on (1, 0), which no data row holds, so it is found.
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return apply_table(inputs, {false, true, true, true});
    });
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return apply_table(inputs, {false, false, true, true});
    });
    ON_CALL(call_copy, call_copy(30, _)).WillByDefault([](node_id, const bits_t& inputs) {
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
    EXPECT_CALL(call_copy, call_copy(10, data_row(third_seen, 1))).WillOnce(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, _)).Times(1);
    sut.find_partner(traced);
}

TEST_F(DagPartnerFinderTest, EachCopyIsEvaluatedOnEachDataRowsInputsAsItsWiringHandsThem) {
    kept = {swapped(near)};
    InSequence order;
    expect_every_data_row(10, {1, 0});
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(DagPartnerFinderTest, AWiringThatHandsOneInputTwiceGivesTheCopyThatBitTwice) {
    kept = {wired_cut{.cut = near, .wiring = {1, 1}}};
    InSequence order;
    expect_every_data_row(10, {1, 1});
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
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return apply_table(inputs, {false, true, false, false});
    });
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid), swapped(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(DagPartnerFinderTest, AmongSeveralSurvivingWiringsTheFrontmostEntryIsFound) {
    // near gives a ^ b, which agrees with every row wired either way.
    kept = {swapped(near), in_order(mid), in_order(near)};
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return apply_table(inputs, {false, true, true, false});
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(DagPartnerFinderTest, AKeptCutThatLeftTheModelIsDroppedWithEveryEntry) {
    kept = {in_order(near), swapped(mid), swapped(near), in_order(far)};
    ON_CALL(has_node, has_node(10)).WillByDefault(Return(false));
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault(Return(false));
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
