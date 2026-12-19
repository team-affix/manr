#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_record_replacer.hpp"

namespace {

using ::testing::Invoke;
using ::testing::NiceMock;

struct MockDropRecords {
    MOCK_METHOD(std::vector<record>, drop_records, (evaluation&, const std::vector<node_id>&), (const));
};

// An evaluation with a record for 1, which owns an evaluation; a candidate's call whose body evaluation has records
// for its nodes 11 and 12, of which 12 owns one.
struct DagRecordReplacerTest : public ::testing::Test {
    NiceMock<MockDropRecords> drop_records;
    dag_record_replacer<NiceMock<MockDropRecords>> sut{drop_records};
    evaluation replaced{.expression = nullptr, .arguments = {}, .records = {}, .owners = {1}};
    record call{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}};

    static std::unique_ptr<evaluation> make_owned() {
        return std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {},
                                                       .owners = {}});
    }
    void SetUp() override {
        record owner{.outputs = bit_column::pack({false}), .steps = 1, .evaluations = {}};
        owner.evaluations.push_back(make_owned());
        replaced.records.emplace(1, std::move(owner));
        std::unique_ptr<evaluation> body = make_owned();
        body->records.emplace(11, record{.outputs = bit_column::pack({false}), .steps = 1, .evaluations = {}});
        record inner{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}};
        inner.evaluations.push_back(make_owned());
        body->records.emplace(12, std::move(inner));
        body->owners.insert(12);
        call.evaluations.push_back(std::move(body));
    }
};

}

TEST_F(DagRecordReplacerTest, TheFreedNodesRecordsAreDroppedAndReturned) {
    EXPECT_CALL(drop_records, drop_records(::testing::Ref(replaced), std::vector<node_id>{3, 2}))
        .WillOnce(Invoke([](evaluation&, const std::vector<node_id>&) {
            std::vector<record> dropped;
            dropped.push_back(record{.outputs = bit_column::pack({true}), .steps = 4, .evaluations = {}});
            return dropped;
        }));
    const std::vector<record> taken = sut.replace_records(replaced, {3, 2}, {}, std::move(call));
    ASSERT_EQ(taken.size(), 1u);
    EXPECT_EQ(taken[0].steps, 4u);
}

TEST_F(DagRecordReplacerTest, CreatedNodesTakeTheirBodyNodesRecordsAndOwnersFollow) {
    sut.replace_records(replaced, {}, {{11, 21}, {12, 22}}, std::move(call));
    EXPECT_EQ(replaced.records.at(21).outputs, bit_column::pack({false}));
    EXPECT_EQ(replaced.records.at(22).evaluations.size(), 1u);
    EXPECT_EQ(replaced.owners, (std::set<node_id>{1, 22}));
}
