#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/partner_finder.hpp"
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
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
// What the copy of the kept cut rooted at `root` gives on some inputs: each copy's callable asks it, so a test sees
// which copies are called on which rows.
struct MockCallCopy {
    MOCK_METHOD(bool, call_copy, (node_id root, const bits_t& inputs));
};

using finder_t = partner_finder<NiceMock<MockGetCuts>, NiceMock<MockSetCuts>, NiceMock<MockHasNode>,
                                NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockCopyCut>,
                                NiceMock<MockMakeName>>;

// The first cut is rooted at 1, with interior {1, 2, 3}, the edge 4 and two inputs; it sees three rows, (0, 0) → 0,
// (0, 1) → 1 and (1, 1) → 0, so !a && b. The index keeps `near` (rooted at 10, edge 12), `mid` (rooted at 20, edge
// 22) and `far` (rooted at 30, edge 32) with two inputs, in that order, each wired in order (`in_order`; `swapped`
// hands a copy's first param the second input and its second param the first). By default every node is listed, each kept
// cut's region is its root and one more node with its frontier as edges, its signature takes two inputs, and its
// copy calls `call_copy` with its root, which gives !a && b. Names are "name".
struct PartnerFinderTest : public ::testing::Test {
    NiceMock<MockGetCuts> get_cuts;
    NiceMock<MockSetCuts> set_cuts;
    NiceMock<MockHasNode> has_node;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockCallCopy> call_copy;
    finder_t sut{get_cuts, set_cuts, has_node, find_region, find_signature, copy_cut, make_name};

    expression model{.parameter_count = 2, .roots = {1}, .nodes = {}};
    cut first{.expression = &model, .root = 1, .frontier = {4}};
    traced_cut traced{.cut = first,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 2},
                      .rows = {make_row({false, false}, false), make_row({false, true}, true),
                               make_row({true, true}, false)}};
    cut near{.expression = &model, .root = 10, .frontier = {12}};
    cut mid{.expression = &model, .root = 20, .frontier = {22}};
    cut far{.expression = &model, .root = 30, .frontier = {32}};
    cuts_t kept{in_order(near), in_order(mid), in_order(far)};
    function_signature signature{.parameter_count = 2};

    static cut_row make_row(bits_t inputs, bool output) {
        return cut_row{.evaluation = nullptr,
                       .trace_record = nullptr,
                       .example = example{.inputs = std::move(inputs), .output = output},
                       .interior_steps = 1};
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
            .callable = [this, root](record&, size_t&, const bits_t& arguments) {
                return call_copy.call_copy(root, arguments);
            },
            .expression = nullptr});
        return copied_cut{.helper = helper, .copied = {}, .edge_params = {}};
    }

    void SetUp() override {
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
            return !inputs[0] && inputs[1];
        });
        ON_CALL(make_name, make_name()).WillByDefault(Return("name"));
    }
};

}

TEST_F(PartnerFinderTest, TheCutsKeptWithAsManyInputsAsTheFirstAreLookedUp) {
    traced.signature.parameter_count = 3;
    const cuts_t none;
    EXPECT_CALL(get_cuts, get_cuts(3u)).WillOnce(ReturnRef(none));
    sut.find_partner(traced);
}

TEST_F(PartnerFinderTest, NoCutKeptFindsNoneAndWritesBackNothing) {
    kept.clear();
    EXPECT_CALL(set_cuts, set_cuts(2u, cuts_t{}));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(PartnerFinderTest, TheFirstKeptCutAgreeingOnEveryRowIsFoundAndTakenOutOfTheIndex) {
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(PartnerFinderTest, AKeptCutWhoseRootLeftTheModelIsDroppedUncopiedAndTheNextFound) {
    ON_CALL(has_node, has_node(10)).WillByDefault(Return(false));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, AKeptCutWhoseFrontierNodeLeftTheModelIsDropped) {
    ON_CALL(has_node, has_node(12)).WillByDefault(Return(false));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, EveryKeptCutHavingLeftTheModelFindsNoneAndEmptiesTheIndex) {
    ON_CALL(has_node, has_node(_)).WillByDefault(Return(false));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, cuts_t{}));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(PartnerFinderTest, AKeptCutWhoseSignatureChangedIsDroppedUncopied) {
    ON_CALL(find_signature, find_signature(near, _)).WillByDefault(Return(function_signature{.parameter_count = 3}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, AKeptCutSharingAnInteriorNodeWithTheFirstIsKeptUncopiedAndUntried) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, AKeptCutWithTheFirstsRootAmongItsEdgesIsKeptUntried) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 11}, .edges = {12, 1}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, AKeptCutRootedAtAnEdgeOfTheFirstIsKeptUntried) {
    near.root = 4;
    kept = {in_order(near)};
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(PartnerFinderTest, TheFirstCutKeptInTheIndexIsNeverItsOwnPartner) {
    kept = {in_order(first), in_order(mid)};
    ON_CALL(find_region, find_region(first)).WillByDefault(Return(traced.region));
    EXPECT_CALL(copy_cut, copy_cut(first, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(first)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, AKeptCutIsCopiedWithItsRegionAndSignatureUnderANewName) {
    kept = {in_order(near)};
    const cut_region near_region = region_of(near);
    EXPECT_CALL(find_region, find_region(near)).WillOnce(Return(near_region));
    EXPECT_CALL(find_signature, find_signature(near, near_region)).WillOnce(Return(signature));
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("fresh"));
    EXPECT_CALL(copy_cut, copy_cut(near, near_region, signature, std::string("fresh")))
        .WillOnce(Return(make_copy(near)));
    sut.find_partner(traced);
}

TEST_F(PartnerFinderTest, EveryKeptCutIsCopiedBeforeAnyRowIsTried) {
    InSequence order;
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).WillOnce(Return(make_copy(near)));
    EXPECT_CALL(copy_cut, copy_cut(mid, _, _, _)).WillOnce(Return(make_copy(mid)));
    EXPECT_CALL(copy_cut, copy_cut(far, _, _, _)).WillOnce(Return(make_copy(far)));
    EXPECT_CALL(call_copy, call_copy(_, _)).Times(AnyNumber());
    sut.find_partner(traced);
}

TEST_F(PartnerFinderTest, EachCopyIsCalledOnTheRowsInputs) {
    kept = {in_order(near)};
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, false}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, true}))).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, true}))).WillOnce(Return(false));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(PartnerFinderTest, TheRowsAreGoneThroughOneByOneEachTryingEveryCopyLeft) {
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, false}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(20, (bits_t{false, false}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(30, (bits_t{false, false}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, true}))).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(20, (bits_t{false, true}))).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(30, (bits_t{false, true}))).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, true}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(20, (bits_t{true, true}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(30, (bits_t{true, true}))).WillOnce(Return(false));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(PartnerFinderTest, ACopyRejectedByTheFirstRowIsNeverCalledOnALaterRow) {
    ON_CALL(call_copy, call_copy(10, (bits_t{false, false}))).WillByDefault(Return(true));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, false}))).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, true}))).Times(0);
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, true}))).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, ACopyRejectedByAMiddleRowIsNeverCalledOnTheLastRow) {
    ON_CALL(call_copy, call_copy(10, (bits_t{false, true}))).WillByDefault(Return(false));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, false}))).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, true}))).Times(1);
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, true}))).Times(0);
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, ACopyAgreeingOnEveryRowButTheLastIsNotFound) {
    ON_CALL(call_copy, call_copy(10, (bits_t{true, true}))).WillByDefault(Return(true));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, OnceNoCopyIsLeftTheLaterRowsAreNotTried) {
    // The first row rejects near and mid, the second far: the third row is never tried.
    ON_CALL(call_copy, call_copy(10, (bits_t{false, false}))).WillByDefault(Return(true));
    ON_CALL(call_copy, call_copy(20, (bits_t{false, false}))).WillByDefault(Return(true));
    ON_CALL(call_copy, call_copy(30, (bits_t{false, true}))).WillByDefault(Return(false));
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(1);
    EXPECT_CALL(call_copy, call_copy(20, _)).Times(1);
    EXPECT_CALL(call_copy, call_copy(30, _)).Times(2);
    EXPECT_CALL(call_copy, call_copy(_, (bits_t{true, true}))).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid), in_order(far)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(PartnerFinderTest, KeptCutsDisagreeingWithTheRowsStayInTheIndex) {
    ON_CALL(call_copy, call_copy(_, _)).WillByDefault(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid), in_order(far)})));
    EXPECT_FALSE(sut.find_partner(traced).has_value());
}

TEST_F(PartnerFinderTest, AmongSeveralSurvivorsTheFirstInTheIndexIsFound) {
    // near disagrees on the second row; mid and far agree on every row, and mid comes first.
    ON_CALL(call_copy, call_copy(10, (bits_t{false, true}))).WillByDefault(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, ACopyThatFailsToEvaluateDisagreesAndIsNotCalledAgain) {
    ON_CALL(call_copy, call_copy(10, (bits_t{false, false}))).WillByDefault([](node_id, const bits_t&) -> bool {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
    });
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(1);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(far)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}

TEST_F(PartnerFinderTest, AKeptCutDifferingFromTheFirstOnlyOffItsRowsIsFound) {
    // near gives a || b and mid gives b: each differs from !a && b on (1, 1), the last row. far gives a ^ b: it
    // differs from !a && b only on (1, 0), which no row holds, so it is found.
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return inputs[0] || inputs[1];
    });
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault([](node_id, const bits_t& inputs) { return inputs[1]; });
    ON_CALL(call_copy, call_copy(30, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return inputs[0] != inputs[1];
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), in_order(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(far)));
}

TEST_F(PartnerFinderTest, AFirstCutSeeingNoRowsTakesTheFirstCopy) {
    traced.rows.clear();
    EXPECT_CALL(call_copy, call_copy(_, _)).Times(0);
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(near)));
}

TEST_F(PartnerFinderTest, TheIndexIsWrittenBackOnceAfterEveryRowIsTried) {
    kept = {in_order(near)};
    InSequence order;
    EXPECT_CALL(get_cuts, get_cuts(2u)).WillOnce(ReturnRef(kept));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).WillOnce(Return(make_copy(near)));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, true}))).WillOnce(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, _)).Times(1);
    sut.find_partner(traced);
}

TEST_F(PartnerFinderTest, EachCopyIsCalledOnTheRowsInputsAsItsWiringHandsThem) {
    kept = {swapped(near)};
    InSequence order;
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{false, false}))).WillOnce(Return(false));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, false}))).WillOnce(Return(true));
    EXPECT_CALL(call_copy, call_copy(10, (bits_t{true, true}))).WillOnce(Return(false));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(PartnerFinderTest, AKeptCutWithSeveralEntriesIsLookedAtAndCopiedOnce) {
    kept = {in_order(near), swapped(near), in_order(mid), swapped(near)};
    EXPECT_CALL(find_signature, find_signature(_, _)).Times(AnyNumber());
    EXPECT_CALL(has_node, has_node(10)).Times(1);
    EXPECT_CALL(find_region, find_region(near)).Times(1);
    EXPECT_CALL(find_signature, find_signature(near, _)).Times(1);
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).WillOnce(Return(make_copy(near)));
    EXPECT_CALL(copy_cut, copy_cut(mid, _, _, _)).WillOnce(Return(make_copy(mid)));
    sut.find_partner(traced);
}

TEST_F(PartnerFinderTest, AnEntryWhoseWiringSwapsTheInputsIsFoundAndAllItsCutsEntriesTakenOut) {
    // near gives a && !b: wired in order it disagrees on (0, 1); swapped it gives !a && b, as the first cut. mid gives
    // false and disagrees either way.
    kept = {in_order(near), swapped(near), in_order(mid), swapped(mid)};
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return inputs[0] && !inputs[1];
    });
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid), swapped(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(PartnerFinderTest, AmongSeveralSurvivingWiringsTheFrontmostEntryIsFound) {
    // near gives a ^ b, which agrees with every row wired either way.
    kept = {swapped(near), in_order(mid), in_order(near)};
    ON_CALL(call_copy, call_copy(10, _)).WillByDefault([](node_id, const bits_t& inputs) {
        return inputs[0] != inputs[1];
    });
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(swapped(near)));
}

TEST_F(PartnerFinderTest, AKeptCutThatLeftTheModelIsDroppedWithEveryEntry) {
    kept = {in_order(near), swapped(mid), swapped(near), in_order(far)};
    ON_CALL(has_node, has_node(10)).WillByDefault(Return(false));
    ON_CALL(call_copy, call_copy(20, _)).WillByDefault(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{swapped(mid)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(far)));
}

TEST_F(PartnerFinderTest, AnOverlappingKeptCutKeepsEveryEntryUntried) {
    kept = {in_order(near), swapped(near), in_order(mid)};
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(call_copy, call_copy(10, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{in_order(near), swapped(near)})));
    EXPECT_EQ(sut.find_partner(traced), std::optional<wired_cut>(in_order(mid)));
}
