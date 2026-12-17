#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_evaluation_lister.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockGetRecords {
    MOCK_METHOD(std::vector<record>&, get_records, ());
};
struct MockFindEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, find_evaluations,
                (record&, const expression*, const std::vector<node_id>&), (const));
};

// Two trace records; the helper is evaluated twice under the first and not at all under the second.
struct DagEvaluationListerTest : public ::testing::Test {
    NiceMock<MockGetRecords> get_records;
    NiceMock<MockFindEvaluations> find_evaluations;
    dag_evaluation_lister<NiceMock<MockGetRecords>, NiceMock<MockFindEvaluations>> sut{get_records,
                                                                                       find_evaluations};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::vector<record> records;
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};

    void SetUp() override {
        records.push_back(record{.outputs = {}, .steps = 0, .evaluations = {}});
        records.push_back(record{.outputs = {}, .steps = 0, .evaluations = {}});
        ON_CALL(get_records, get_records()).WillByDefault(ReturnRef(records));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[0]), &helper, _))
            .WillByDefault(Return(std::vector<evaluation*>{&first, &second}));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[1]), &helper, _))
            .WillByDefault(Return(std::vector<evaluation*>{}));
    }
};

}

TEST_F(DagEvaluationListerTest, EveryEvaluationOfTheExpressionIsListedWithTheTraceRecordItIsUnder) {
    EXPECT_EQ(sut.list_evaluations(&helper),
              (std::vector<std::pair<evaluation*, record*>>{{&first, &records[0]}, {&second, &records[0]}}));
}

TEST_F(DagEvaluationListerTest, AnExpressionNeverEvaluatedHasNone) {
    ON_CALL(find_evaluations, find_evaluations(_, _, _)).WillByDefault(Return(std::vector<evaluation*>{}));
    EXPECT_TRUE(sut.list_evaluations(&helper).empty());
}
