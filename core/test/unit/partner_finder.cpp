#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/partner_finder.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using cuts_t = std::vector<cut>;
using table_t = std::vector<bool>;
using wiring_t = std::vector<size_t>;
using definition_t = std::shared_ptr<const function_definition>;

struct MockGetCuts {
    MOCK_METHOD(cuts_t, get_cuts, (const table_t&), (const));
};
struct MockSetCuts {
    MOCK_METHOD(void, set_cuts, (const table_t&, cuts_t));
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
struct MockFindFingerprint {
    MOCK_METHOD(std::optional<fingerprint>, find_fingerprint, (const function_definition&), (const));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using finder_t = partner_finder<NiceMock<MockGetCuts>, NiceMock<MockSetCuts>, NiceMock<MockHasNode>,
                                NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockCopyCut>,
                                NiceMock<MockFindFingerprint>, NiceMock<MockMakeName>>;

// The first cut is rooted at 1, with interior {1, 2, 3} and the edge 4. The index keeps `near` (rooted at 10, edge
// 12) and `far` (rooted at 20, edge 22) under the first cut's table, in that order. By default every node is listed,
// each kept cut's region is its root and one more node with its frontier as edges, its signature takes two inputs,
// and its copy, `copy_helper`, has the table again with its inputs in the first's order. Names are "name".
struct PartnerFinderTest : public ::testing::Test {
    NiceMock<MockGetCuts> get_cuts;
    NiceMock<MockSetCuts> set_cuts;
    NiceMock<MockHasNode> has_node;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockFindFingerprint> find_fingerprint;
    NiceMock<MockMakeName> make_name;
    finder_t sut{get_cuts, set_cuts, has_node, find_region, find_signature, copy_cut, find_fingerprint, make_name};

    expression model{.parameter_count = 2, .roots = {1}, .nodes = {}};
    cut first{.expression = &model, .root = 1, .frontier = {4}};
    traced_cut traced{.cut = first,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 2},
                      .rows = {}};
    fingerprint print{.table = {false, false, true, false}, .order = {0, 1}};
    cut near{.expression = &model, .root = 10, .frontier = {12}};
    cut far{.expression = &model, .root = 20, .frontier = {22}};
    function_signature signature{.parameter_count = 2};
    definition_t copy_helper = std::make_shared<const function_definition>(
        function_definition{.name = "copy", .parameter_count = 2, .callable = {}, .expression = nullptr});

    static cut_region region_of(const cut& kept) {
        return cut_region{.interior = {kept.root, kept.root + 1}, .edges = kept.frontier, .reads_arguments = true};
    }

    void SetUp() override {
        // A test that expects some calls lets every other call through.
        EXPECT_CALL(has_node, has_node(_)).Times(AnyNumber());
        EXPECT_CALL(find_region, find_region(_)).Times(AnyNumber());
        EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(AnyNumber());
        EXPECT_CALL(find_fingerprint, find_fingerprint(_)).Times(AnyNumber());
        ON_CALL(get_cuts, get_cuts(_)).WillByDefault(Return(cuts_t{near, far}));
        ON_CALL(has_node, has_node(_)).WillByDefault(Return(true));
        ON_CALL(find_region, find_region(_)).WillByDefault([](const cut& kept) { return region_of(kept); });
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(copy_cut, copy_cut(_, _, _, _))
            .WillByDefault(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
        ON_CALL(find_fingerprint, find_fingerprint(_)).WillByDefault(Return(print));
        ON_CALL(make_name, make_name()).WillByDefault(Return("name"));
    }
};

}

TEST_F(PartnerFinderTest, TheCutsKeptUnderTheFirstsTableAreLookedUp) {
    EXPECT_CALL(get_cuts, get_cuts(print.table)).WillOnce(Return(cuts_t{}));
    sut.find_partner(traced, print);
}

TEST_F(PartnerFinderTest, NoCutKeptUnderTheTableFindsNoneAndLeavesTheTableEmpty) {
    ON_CALL(get_cuts, get_cuts(_)).WillByDefault(Return(cuts_t{}));
    EXPECT_CALL(set_cuts, set_cuts(print.table, cuts_t{}));
    EXPECT_FALSE(sut.find_partner(traced, print).has_value());
}

TEST_F(PartnerFinderTest, TheFirstKeptCutThatStillFitsIsFoundAndTakenOutOfTheIndex) {
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{far})));
    const std::optional<partner> found = sut.find_partner(traced, print);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().cut, near);
}

TEST_F(PartnerFinderTest, CutsAfterTheOneFoundAreKeptUnchecked) {
    EXPECT_CALL(has_node, has_node(20)).Times(0);
    EXPECT_CALL(has_node, has_node(22)).Times(0);
    EXPECT_CALL(find_region, find_region(far)).Times(0);
    EXPECT_CALL(copy_cut, copy_cut(far, _, _, _)).Times(0);
    sut.find_partner(traced, print);
}

TEST_F(PartnerFinderTest, AKeptCutWhoseRootLeftTheModelIsDroppedAndTheNextTried) {
    ON_CALL(has_node, has_node(10)).WillByDefault(Return(false));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(print.table, cuts_t{}));
    const std::optional<partner> found = sut.find_partner(traced, print);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().cut, far);
}

TEST_F(PartnerFinderTest, AKeptCutWhoseFrontierNodeLeftTheModelIsDropped) {
    ON_CALL(has_node, has_node(12)).WillByDefault(Return(false));
    EXPECT_CALL(find_region, find_region(near)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(print.table, cuts_t{}));
    const std::optional<partner> found = sut.find_partner(traced, print);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().cut, far);
}

TEST_F(PartnerFinderTest, EveryKeptCutHavingLeftTheModelFindsNoneAndEmptiesTheTable) {
    ON_CALL(has_node, has_node(_)).WillByDefault(Return(false));
    EXPECT_CALL(set_cuts, set_cuts(print.table, cuts_t{}));
    EXPECT_FALSE(sut.find_partner(traced, print).has_value());
}

TEST_F(PartnerFinderTest, AKeptCutSharingAnInteriorNodeWithTheFirstIsKeptUncopiedAndTheNextTried) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{near})));
    const std::optional<partner> found = sut.find_partner(traced, print);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().cut, far);
}

TEST_F(PartnerFinderTest, AKeptCutWithTheFirstsRootAmongItsEdgesIsKept) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 11}, .edges = {12, 1}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{near})));
    EXPECT_EQ(sut.find_partner(traced, print).value().cut, far);
}

TEST_F(PartnerFinderTest, AKeptCutRootedAtAnEdgeOfTheFirstIsKept) {
    near.root = 4;
    ON_CALL(get_cuts, get_cuts(_)).WillByDefault(Return(cuts_t{near}));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{near})));
    EXPECT_FALSE(sut.find_partner(traced, print).has_value());
}

TEST_F(PartnerFinderTest, AKeptCutIsCopiedWithItsRegionAndSignatureUnderANewName) {
    const cut_region near_region = region_of(near);
    EXPECT_CALL(find_region, find_region(near)).WillOnce(Return(near_region));
    EXPECT_CALL(find_signature, find_signature(near, near_region)).WillOnce(Return(signature));
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("fresh"));
    EXPECT_CALL(copy_cut, copy_cut(near, near_region, signature, std::string("fresh")))
        .WillOnce(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
    EXPECT_CALL(find_fingerprint, find_fingerprint(::testing::Ref(*copy_helper))).WillOnce(Return(print));
    sut.find_partner(traced, print);
}

TEST_F(PartnerFinderTest, AKeptCutWhoseTableChangedIsDroppedAndTheNextTried) {
    EXPECT_CALL(find_fingerprint, find_fingerprint(_))
        .WillOnce(Return(fingerprint{.table = {false, true}, .order = {0}}))
        .WillOnce(Return(print));
    EXPECT_CALL(set_cuts, set_cuts(print.table, cuts_t{}));
    EXPECT_EQ(sut.find_partner(traced, print).value().cut, far);
}

TEST_F(PartnerFinderTest, AKeptCutWithNoFingerprintNowIsDropped) {
    EXPECT_CALL(find_fingerprint, find_fingerprint(_)).WillOnce(Return(std::nullopt)).WillOnce(Return(print));
    EXPECT_CALL(set_cuts, set_cuts(print.table, cuts_t{}));
    EXPECT_EQ(sut.find_partner(traced, print).value().cut, far);
}

TEST_F(PartnerFinderTest, NoKeptCutStillFittingFindsNoneAndKeepsOnlyTheOverlappingOnes) {
    ON_CALL(find_region, find_region(near))
        .WillByDefault(Return(cut_region{.interior = {10, 2}, .edges = {12}, .reads_arguments = true}));
    ON_CALL(find_fingerprint, find_fingerprint(_)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{near})));
    EXPECT_FALSE(sut.find_partner(traced, print).has_value());
}

TEST_F(PartnerFinderTest, InputsInTheSameOrderAreWiredStraight) {
    EXPECT_EQ(sut.find_partner(traced, print).value().wiring, (wiring_t{0, 1}));
}

TEST_F(PartnerFinderTest, AKeptCutTakingItsInputsInTheOtherOrderIsWiredCrossed) {
    // The first's order is (0, 1) and the kept cut's (1, 0): its input 1 is the first's input 0, and its input 0 the
    // first's input 1.
    ON_CALL(find_fingerprint, find_fingerprint(_))
        .WillByDefault(Return(fingerprint{.table = print.table, .order = {1, 0}}));
    EXPECT_EQ(sut.find_partner(traced, print).value().wiring, (wiring_t{1, 0}));
}

TEST_F(PartnerFinderTest, EachKeptInputIsHandedTheFirstsInputAtTheSamePlaceOfTheOrders) {
    traced.signature.parameter_count = 3;
    const fingerprint first_print{.table = print.table, .order = {2, 0}};
    ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 3}));
    ON_CALL(find_fingerprint, find_fingerprint(_))
        .WillByDefault(Return(fingerprint{.table = print.table, .order = {1, 2}}));
    // Kept input 1 takes the first's input 2, kept input 2 the first's input 0, and kept input 0, ignored, the first's
    // input 0.
    EXPECT_EQ(sut.find_partner(traced, first_print).value().wiring, (wiring_t{0, 2, 0}));
}

TEST_F(PartnerFinderTest, AnInputTheKeptCutIgnoresIsHandedTheFirstsFirstInput) {
    const fingerprint first_print{.table = {false, true}, .order = {1}};
    ON_CALL(find_fingerprint, find_fingerprint(_))
        .WillByDefault(Return(fingerprint{.table = {false, true}, .order = {0}}));
    EXPECT_EQ(sut.find_partner(traced, first_print).value().wiring, (wiring_t{1, 0}));
}

TEST_F(PartnerFinderTest, TheWiringHasOneEntryPerInputOfTheKeptCut) {
    ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 4}));
    ON_CALL(find_fingerprint, find_fingerprint(_))
        .WillByDefault(Return(fingerprint{.table = print.table, .order = {3, 1}}));
    EXPECT_EQ(sut.find_partner(traced, print).value().wiring, (wiring_t{0, 1, 0, 0}));
}

TEST_F(PartnerFinderTest, TheIndexIsWrittenBackOnceAfterTheLookup) {
    InSequence order;
    EXPECT_CALL(get_cuts, get_cuts(print.table)).WillOnce(Return(cuts_t{near, far}));
    EXPECT_CALL(copy_cut, copy_cut(near, _, _, _))
        .WillOnce(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
    EXPECT_CALL(set_cuts, set_cuts(print.table, _)).Times(1);
    sut.find_partner(traced, print);
}
