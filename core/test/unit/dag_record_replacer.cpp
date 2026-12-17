#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_record_replacer.hpp"

namespace {

// An evaluation with records for 1, 2 and 3, of which 2 owns an evaluation; a candidate's call whose body evaluation
// has records for its nodes 11 and 12, of which 12 owns one.
struct DagRecordReplacerTest : public ::testing::Test {
    dag_record_replacer sut;
    evaluation replaced{.expression = nullptr, .arguments = {}, .records = {}, .owners = {2}};
    record call{.outputs = {true}, .steps = 1, .evaluations = {}};

    static std::unique_ptr<evaluation> make_owned() {
        return std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {},
                                                       .owners = {}});
    }
    void SetUp() override {
        replaced.records.emplace(1, record{.outputs = {true}, .steps = 0, .evaluations = {}});
        record owner{.outputs = {false}, .steps = 1, .evaluations = {}};
        owner.evaluations.push_back(make_owned());
        replaced.records.emplace(2, std::move(owner));
        replaced.records.emplace(3, record{.outputs = {true}, .steps = 1, .evaluations = {}});
        std::unique_ptr<evaluation> body = make_owned();
        body->records.emplace(11, record{.outputs = {false}, .steps = 1, .evaluations = {}});
        record inner{.outputs = {true}, .steps = 1, .evaluations = {}};
        inner.evaluations.push_back(make_owned());
        body->records.emplace(12, std::move(inner));
        body->owners.insert(12);
        call.evaluations.push_back(std::move(body));
    }
};

}

TEST_F(DagRecordReplacerTest, FreedRecordsAreTakenOutInOrderWithWhatTheyOwn) {
    const std::vector<record> taken = sut.replace_records(replaced, {3, 2}, {}, std::move(call));
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_EQ(taken[0].outputs, (std::vector<bool>{true}));
    EXPECT_EQ(taken[1].evaluations.size(), 1u);
    EXPECT_EQ(replaced.records.size(), 1u);
    EXPECT_TRUE(replaced.owners.empty());
}

TEST_F(DagRecordReplacerTest, CreatedNodesTakeTheirBodyNodesRecordsAndOwnersFollow) {
    sut.replace_records(replaced, {}, {{11, 21}, {12, 22}}, std::move(call));
    EXPECT_EQ(replaced.records.at(21).outputs, (std::vector<bool>{false}));
    EXPECT_EQ(replaced.records.at(22).evaluations.size(), 1u);
    EXPECT_EQ(replaced.owners, (std::set<node_id>{2, 22}));
}
