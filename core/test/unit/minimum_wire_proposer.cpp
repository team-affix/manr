#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "proposers/minimum_wire_proposer.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;
using reduct_t = std::optional<std::vector<size_t>>;

struct MockJoinColumns {
    MOCK_METHOD(bit_column, join_columns, (const std::vector<const bit_column*>&), (const));
};
struct MockRankWires {
    MOCK_METHOD(std::vector<size_t>, rank_wires,
                (const std::vector<const bit_column*>&, const std::vector<const bit_column*>&, const bit_column&, size_t),
                (const));
};
struct MockFindReduct {
    MOCK_METHOD(reduct_t, find_reduct, (const std::vector<const bit_column*>&, const bit_column&, size_t, size_t),
                (const));
};

// One evaluation of three rows with nodes 10 to 40 and one argument; the cut gave `output` there. Candidates 10 to 40,
// the current wire 20. Sets have at most two wires, the pool holds three, and a search tries at most 7 wires. By
// default no set is found, the ranker ranks the others newest first, and the one row's column is joined as it is.
struct MinimumWireProposerTest : public ::testing::Test {
    NiceMock<MockJoinColumns> join_columns;
    NiceMock<MockRankWires> rank_wires;
    NiceMock<MockFindReduct> find_reduct;
    minimum_wire_proposer<NiceMock<MockJoinColumns>, NiceMock<MockRankWires>, NiceMock<MockFindReduct>> sut{
        join_columns, rank_wires, find_reduct, 2, 3, 7};

    const bit_column output = bit_column::pack({true, false, true});
    evaluation evaluated;
    std::vector<node_id> candidates{10, 20, 30, 40};
    std::vector<node_id> current{20};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = false};

    void SetUp() override {
        evaluated.arguments = columns{.row_count = 3, .bits = {bit_column::pack({false, false, true})}};
        for (const node_id wire : candidates)
            evaluated.records.emplace(wire, record{.outputs = bit_column::pack({wire == 30, wire == 40, false}),
                                                   .steps = 0, .evaluations = {}});
        rows.push_back(cut_row{.evaluation = &evaluated, .trace_record = nullptr,
                               .seen = example_columns{.inputs = {}, .output = output}, .interior_steps = 0});
        ON_CALL(join_columns, join_columns(_))
            .WillByDefault([](const std::vector<const bit_column*>& parts) { return *parts.front(); });
        ON_CALL(find_reduct, find_reduct(_, _, _, _)).WillByDefault(Return(reduct_t()));
        ON_CALL(rank_wires, rank_wires(_, _, _, _))
            .WillByDefault([](const std::vector<const bit_column*>&, const std::vector<const bit_column*>& ranked,
                              const bit_column&, size_t count) {
                std::vector<size_t> order;
                for (size_t index = ranked.size(); index > 0 && order.size() < count; --index)
                    order.push_back(index - 1);
                return order;
            });
    }
    // The columns a search is handed, by value.
    static std::vector<bit_column> read_pool(const std::vector<const bit_column*>& pool) {
        std::vector<bit_column> read;
        for (const bit_column* const column : pool)
            read.push_back(*column);
        return read;
    }
};

}

TEST_F(MinimumWireProposerTest, ProposesTheFirstSetFoundTryingSmallerSetsFirst) {
    {
        InSequence order;
        EXPECT_CALL(find_reduct, find_reduct(_, Eq(output), 0, 7)).WillOnce(Return(reduct_t()));
        EXPECT_CALL(find_reduct, find_reduct(_, Eq(output), 1, 7)).WillOnce(Return(reduct_t()));
        EXPECT_CALL(find_reduct, find_reduct(_, Eq(output), 2, 7))
            .WillOnce(Return(reduct_t(std::vector<size_t>{0, 2})));
    }
    // The pool: the current wire, then the other candidates as ranked.
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{20, 30}}));
}

TEST_F(MinimumWireProposerTest, PoolsTheCurrentWiresThenTheRankedCandidatesUpToThePoolSize) {
    std::vector<bit_column> pooled;
    ON_CALL(find_reduct, find_reduct(_, _, 0, _))
        .WillByDefault([&](const std::vector<const bit_column*>& pool, const bit_column&, size_t, size_t) {
            pooled = read_pool(pool);
            return reduct_t();
        });
    sut.propose_wires(request);
    EXPECT_EQ(pooled, (std::vector<bit_column>{evaluated.records.at(20).outputs, evaluated.records.at(40).outputs,
                                               evaluated.records.at(30).outputs}));
}

TEST_F(MinimumWireProposerTest, ReadsTheArgumentsLastWhenTheCutDoesAndLeavesThemOutOfTheProposal) {
    request.reads_arguments = true;
    std::vector<bit_column> pooled;
    ON_CALL(find_reduct, find_reduct(_, _, 1, _))
        .WillByDefault([&](const std::vector<const bit_column*>& pool, const bit_column&, size_t, size_t) {
            pooled = read_pool(pool);
            return reduct_t(std::vector<size_t>{1, 3});
        });
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{40}}));
    ASSERT_EQ(pooled.size(), 4u);
    EXPECT_EQ(pooled.back(), evaluated.arguments.bits.front());
}

TEST_F(MinimumWireProposerTest, RanksTheOtherCandidatesGivenTheCurrentWiresAndArgumentsToFillThePool) {
    request.reads_arguments = true;
    const std::vector<bit_column> given{evaluated.records.at(20).outputs, evaluated.arguments.bits.front()};
    const std::vector<bit_column> others{evaluated.records.at(10).outputs, evaluated.records.at(30).outputs,
                                         evaluated.records.at(40).outputs};
    EXPECT_CALL(rank_wires, rank_wires(_, _, Eq(output), 2))
        .WillOnce([&](const std::vector<const bit_column*>& known, const std::vector<const bit_column*>& ranked,
                      const bit_column&, size_t) {
            EXPECT_EQ(read_pool(known), given);
            EXPECT_EQ(read_pool(ranked), others);
            return std::vector<size_t>{0, 2};
        });
    std::vector<bit_column> pooled;
    ON_CALL(find_reduct, find_reduct(_, _, 0, _))
        .WillByDefault([&](const std::vector<const bit_column*>& pool, const bit_column&, size_t, size_t) {
            pooled = read_pool(pool);
            return reduct_t();
        });
    sut.propose_wires(request);
    EXPECT_EQ(pooled, (std::vector<bit_column>{evaluated.records.at(20).outputs, evaluated.records.at(10).outputs,
                                               evaluated.records.at(40).outputs, evaluated.arguments.bits.front()}));
}

TEST_F(MinimumWireProposerTest, ProposesTheEmptySetForAConstantOutput) {
    ON_CALL(find_reduct, find_reduct(_, _, 0, _)).WillByDefault(Return(reduct_t(std::vector<size_t>{})));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{}}));
}

TEST_F(MinimumWireProposerTest, ProposesNothingWhenNoSetSmallEnoughIsFound) {
    EXPECT_CALL(find_reduct, find_reduct(_, _, _, _)).Times(3);
    EXPECT_CALL(find_reduct, find_reduct(_, _, 3, _)).Times(0);
    EXPECT_EQ(sut.propose_wires(request), proposals_t{});
}

TEST_F(MinimumWireProposerTest, JoinsTheColumnsOfEveryRowOfTheCutInTheRowsOrder) {
    evaluation second;
    second.arguments = evaluated.arguments;
    for (const node_id wire : candidates)
        second.records.emplace(wire, record{.outputs = bit_column::pack({wire == 20}), .steps = 0, .evaluations = {}});
    const bit_column second_output = bit_column::pack({true});
    rows.push_back(cut_row{.evaluation = &second, .trace_record = nullptr,
                           .seen = example_columns{.inputs = {}, .output = second_output}, .interior_steps = 0});
    EXPECT_CALL(join_columns, join_columns(_)).Times(::testing::AnyNumber());
    EXPECT_CALL(join_columns, join_columns(std::vector<const bit_column*>{&rows[0].seen.output, &rows[1].seen.output}))
        .WillOnce(Return(output));
    EXPECT_CALL(join_columns, join_columns(std::vector<const bit_column*>{&evaluated.records.at(20).outputs,
                                                                          &second.records.at(20).outputs}))
        .WillOnce(Return(output));
    sut.propose_wires(request);
}

TEST_F(MinimumWireProposerTest, ProposesNothingForACutWithNoRows) {
    rows.clear();
    EXPECT_CALL(find_reduct, find_reduct(_, _, _, _)).Times(0);
    EXPECT_EQ(sut.propose_wires(request), proposals_t{});
}
