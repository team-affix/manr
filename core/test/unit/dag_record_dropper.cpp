#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_record_dropper.hpp"

namespace {

// An evaluation with records for 1, 2 and 3, of which 2 owns an evaluation.
struct DagRecordDropperTest : public ::testing::Test {
    dag_record_dropper sut;
    evaluation dropped_from{.expression = nullptr, .arguments = {}, .records = {}, .owners = {2}};

    void SetUp() override {
        dropped_from.records.emplace(1, record{.outputs = bit_column::pack({true}), .steps = 0, .evaluations = {}});
        record owner{.outputs = bit_column::pack({false}), .steps = 1, .evaluations = {}};
        owner.evaluations.push_back(std::make_unique<evaluation>(
            evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
        dropped_from.records.emplace(2, std::move(owner));
        dropped_from.records.emplace(3, record{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}});
    }
};

}

TEST_F(DagRecordDropperTest, FreedRecordsAreTakenOutInOrderWithWhatTheyOwn) {
    const std::vector<record> taken = sut.drop_records(dropped_from, {3, 2});
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_EQ(taken[0].outputs, bit_column::pack({true}));
    EXPECT_EQ(taken[1].evaluations.size(), 1u);
    EXPECT_EQ(dropped_from.records.size(), 1u);
    EXPECT_TRUE(dropped_from.records.contains(1));
    EXPECT_TRUE(dropped_from.owners.empty());
}

TEST_F(DagRecordDropperTest, NothingFreedLeavesTheEvaluationAsItWas) {
    EXPECT_TRUE(sut.drop_records(dropped_from, {}).empty());
    EXPECT_EQ(dropped_from.records.size(), 3u);
    EXPECT_EQ(dropped_from.owners, (std::set<node_id>{2}));
}
