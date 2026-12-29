#include <cstddef>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "proposers/choosing_wire_proposer.hpp"
#include "value_objects/evaluation.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;
using odds_t = std::vector<size_t>;
using weights_t = std::vector<std::optional<double>>;
using columns_t = std::vector<const bit_column*>;

struct MockChooseOdds {
    MOCK_METHOD(size_t, choose_odds, (const odds_t&));
};
struct MockJoinColumns {
    MOCK_METHOD(bit_column, join_columns, (const columns_t&), (const));
};
struct MockGroupColumns {
    MOCK_METHOD(std::vector<size_t>, group_columns, (const std::vector<bit_column>&), (const));
};
struct MockWeighWires {
    MOCK_METHOD(weights_t, weigh_wires, (const columns_t&, const columns_t&, const bit_column&), (const));
};
struct MockTestSufficiency {
    MOCK_METHOD(bool, test_sufficiency, (const wire_request&, const wires_t&), (const));
};

// One evaluation of two rows with candidates 10, 20 and 30 and one argument; the cut's own wire is 20. Its own wires
// are kept with odds 300 of 1000. By default the cut is rewired (the second way), the one row's column is joined as it
// is, no candidate separates anything, the way taken is the first with odds, and only the set of every candidate
// suffices.
struct ChoosingWireProposerTest : public ::testing::Test {
    NiceMock<MockChooseOdds> choose_odds;
    NiceMock<MockJoinColumns> join_columns;
    NiceMock<MockGroupColumns> group_columns;
    NiceMock<MockWeighWires> weigh_wires;
    NiceMock<MockTestSufficiency> test_sufficiency;
    choosing_wire_proposer<NiceMock<MockChooseOdds>, NiceMock<MockJoinColumns>, NiceMock<MockGroupColumns>,
                           NiceMock<MockWeighWires>,
                           NiceMock<MockTestSufficiency>>
        sut{choose_odds, join_columns, group_columns, weigh_wires, test_sufficiency, 300};

    const bit_column output = bit_column::pack({true, false});
    const bit_column argument = bit_column::pack({false, true});
    evaluation evaluated;
    std::vector<node_id> candidates{10, 20, 30};
    std::vector<node_id> current{20};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = false};

    void SetUp() override {
        evaluated.arguments = columns{.row_count = 2, .bits = {argument}};
        for (const node_id wire : candidates)
            evaluated.records.emplace(wire, record{.outputs = bit_column::pack({wire == 10, wire == 30}),
                                                   .steps = 0, .evaluations = {}});
        rows.push_back(cut_row{.evaluation = &evaluated, .trace_record = nullptr,
                               .seen = example_columns{.inputs = {}, .output = output}, .interior_steps = 0});
        ON_CALL(choose_odds, choose_odds(_)).WillByDefault([](const odds_t& odds) {
            if (odds == odds_t{300, 700}) return size_t{1};
            size_t index = 0;
            while (odds[index] == 0)
                ++index;
            return index;
        });
        ON_CALL(join_columns, join_columns(_)).WillByDefault([](const columns_t& parts) { return *parts.front(); });
        ON_CALL(group_columns, group_columns(_)).WillByDefault(Return(std::vector<size_t>{0, 1, 2}));
        ON_CALL(weigh_wires, weigh_wires(_, _, _)).WillByDefault(Return(weights_t(3)));
        ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([this](const wire_request&, const wires_t& wires) {
            return wires == candidates;
        });
    }
    // Weighings in turn, then none separating.
    void weigh_in_turn(std::vector<weights_t> weighings) {
        auto& expectation = EXPECT_CALL(weigh_wires, weigh_wires(_, _, _));
        for (weights_t& weighing : weighings)
            expectation.WillOnce(Return(weighing));
        expectation.WillRepeatedly(Return(weights_t(3)));
    }
};

}

TEST_F(ChoosingWireProposerTest, ACutSeenOnNoRowIsProposedNothingWithoutAChoice) {
    rows.clear();
    StrictMock<MockChooseOdds> strict_choose;
    choosing_wire_proposer<StrictMock<MockChooseOdds>, NiceMock<MockJoinColumns>, NiceMock<MockGroupColumns>,
                           NiceMock<MockWeighWires>,
                           NiceMock<MockTestSufficiency>>
        proposer{strict_choose, join_columns, group_columns, weigh_wires, test_sufficiency, 300};
    EXPECT_EQ(proposer.propose_wires(request), proposals_t{});
}

TEST_F(ChoosingWireProposerTest, KeepingTheCutsOwnWiresProposesNothing) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{300, 700})).WillOnce(Return(0));
    EXPECT_EQ(sut.propose_wires(request), proposals_t{});
}

TEST_F(ChoosingWireProposerTest, EachWireIsChosenAmongTheSeparatingCandidatesLikelierTheMoreItTells) {
    weigh_in_turn({{std::nullopt, 2.0, 1.0}});
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
        return wires == wires_t{20};
    });
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(AnyNumber());
    EXPECT_CALL(choose_odds, choose_odds(odds_t{0, 1001, 501})).WillOnce(Return(1));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{20}}));
}

TEST_F(ChoosingWireProposerTest, ACandidateThatTellsNothingYetSeparatesRowsHasItsChance) {
    weigh_in_turn({{0.0, std::nullopt, 0.0}});
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(AnyNumber());
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 0, 1})).WillOnce(Return(2));
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
        return wires == wires_t{30};
    });
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{30}}));
}

TEST_F(ChoosingWireProposerTest, TheArgumentsAndTheWiresChosenSoFarAreGivenToTheWeighing) {
    request.reads_arguments = true;
    {
        ::testing::InSequence order;
        EXPECT_CALL(weigh_wires, weigh_wires(::testing::ElementsAre(::testing::Pointee(argument)), _, output))
            .WillOnce(Return(weights_t{1.0, std::nullopt, std::nullopt}));
        EXPECT_CALL(weigh_wires, weigh_wires(::testing::ElementsAre(::testing::Pointee(argument),
                                                                    ::testing::Pointee(bit_column::pack({true, false}))),
                                             _, output))
            .WillOnce(Return(weights_t(3)));
    }
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
        return wires == wires_t{10};
    });
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{10}}));
}

TEST_F(ChoosingWireProposerTest, AWireNotNeededIsLeftOutByChoiceAmongThoseTheRestDoWithout) {
    weigh_in_turn({{1.0, std::nullopt, std::nullopt}, {std::nullopt, std::nullopt, 1.0}});
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
        return wires == wires_t{10, 30} || wires == wires_t{30};
    });
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(AnyNumber());
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 0})).WillOnce(Return(0));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{30}}));
}

TEST_F(ChoosingWireProposerTest, TheSetProposedKeepsTheCandidatesOrder) {
    // The last candidate is taken first; the weighing after it is of the two that separated, and the first is taken.
    weigh_in_turn({{0.5, std::nullopt, 1.0}, {1.0, std::nullopt}});
    ON_CALL(choose_odds, choose_odds(odds_t{501, 0, 1001})).WillByDefault(Return(2));
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
        return wires == wires_t{10, 30};
    });
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{10, 30}}));
}

TEST_F(ChoosingWireProposerTest, ACandidateThatSeparatedNothingIsNotWeighedAgain) {
    weigh_in_turn({{1.0, std::nullopt, 1.0}});
    EXPECT_CALL(weigh_wires, weigh_wires(_, ::testing::SizeIs(2), _)).WillOnce(Return(weights_t(2)));
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault(Return(false));
    ON_CALL(test_sufficiency, test_sufficiency(_, wires_t{10})).WillByDefault(Return(true));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{10}}));
}

TEST_F(ChoosingWireProposerTest, CandidatesOfOneGroupAreWeighedOnceAndEachHasThatWeightsOdds) {
    ON_CALL(group_columns, group_columns(_)).WillByDefault(Return(std::vector<size_t>{0, 1, 0}));
    EXPECT_CALL(weigh_wires, weigh_wires(_, ::testing::SizeIs(2), _))
        .WillOnce(Return(weights_t{1.0, 0.5}))
        .WillRepeatedly(Return(weights_t(2)));
    ON_CALL(choose_odds, choose_odds(odds_t{1001, 501, 1001})).WillByDefault(Return(2));
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault(Return(false));
    ON_CALL(test_sufficiency, test_sufficiency(_, wires_t{30})).WillByDefault(Return(true));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{30}}));
}
