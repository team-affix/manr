#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_node_merger.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockRedirectUsages {
    MOCK_METHOD(std::vector<node_id>, redirect_usages, (expression&, const std::vector<dag_usage>&, node_id));
};
struct MockWarmNeighbourhood {
    MOCK_METHOD(void, warm_neighbourhood, (const expression&, node_id));
};
struct MockUnindexColumns {
    MOCK_METHOD(void, unindex_columns, (const expression&, const std::vector<node_id>&));
};
struct MockDropRecords {
    MOCK_METHOD(std::vector<record>, drop_records, (evaluation&, const std::vector<node_id>&), (const));
};
struct MockCountSteps {
    MOCK_METHOD(size_t, count_steps, (const record&), (const));
};
struct MockGetSteps {
    MOCK_METHOD(size_t, get_steps, (const record&), (const));
};
struct MockSetSteps {
    MOCK_METHOD(void, set_steps, (const record&, size_t));
};

// Usages of node 7 pointed at node 3 free 7 and 6; two evaluations under two trace records of 20 and 30 steps, from
// each of which the freed records go, taking 2 and 3 steps.
struct DagNodeMergerTest : public ::testing::Test {
    NiceMock<MockRedirectUsages> redirect_usages;
    NiceMock<MockWarmNeighbourhood> warm_neighbourhood;
    NiceMock<MockUnindexColumns> unindex_columns;
    NiceMock<MockDropRecords> drop_records;
    NiceMock<MockCountSteps> count_steps;
    NiceMock<MockGetSteps> get_steps;
    NiceMock<MockSetSteps> set_steps;
    dag_node_merger<NiceMock<MockRedirectUsages>, NiceMock<MockWarmNeighbourhood>, NiceMock<MockUnindexColumns>,
                    NiceMock<MockDropRecords>, NiceMock<MockCountSteps>, NiceMock<MockGetSteps>,
                    NiceMock<MockSetSteps>>
        sut{redirect_usages, warm_neighbourhood, unindex_columns, drop_records, count_steps, get_steps, set_steps};
    expression model{.parameter_count = 1, .roots = {7}, .nodes = {}};
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record first_root{.outputs = {}, .steps = 0, .evaluations = {}};
    record second_root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<std::pair<evaluation*, record*>> evaluations{{&first, &first_root}, {&second, &second_root}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};

    static std::vector<record> make_dropped(size_t steps) {
        std::vector<record> dropped;
        dropped.push_back(record{.outputs = {}, .steps = steps, .evaluations = {}});
        dropped.push_back(record{.outputs = {}, .steps = 1, .evaluations = {}});
        return dropped;
    }
    void SetUp() override {
        ON_CALL(redirect_usages, redirect_usages(_, _, _)).WillByDefault(Return(std::vector<node_id>{7, 6}));
        ON_CALL(drop_records, drop_records(Ref(first), _)).WillByDefault([](auto&&...) { return make_dropped(1); });
        ON_CALL(drop_records, drop_records(Ref(second), _)).WillByDefault([](auto&&...) { return make_dropped(2); });
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return counted.steps; });
        ON_CALL(get_steps, get_steps(Ref(first_root))).WillByDefault(Return(20));
        ON_CALL(get_steps, get_steps(Ref(second_root))).WillByDefault(Return(30));
    }
};

}

TEST_F(DagNodeMergerTest, TheUsagesArePointedAtTheNodeThenItIsWarmedThenTheFreedKeysGoBeforeAnyRecord) {
    InSequence ordered;
    EXPECT_CALL(redirect_usages, redirect_usages(Ref(model), usages, 3)).WillOnce(Return(std::vector<node_id>{7, 6}));
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(model), 3));
    EXPECT_CALL(unindex_columns, unindex_columns(Ref(model), std::vector<node_id>{7, 6}));
    EXPECT_CALL(drop_records, drop_records(Ref(first), std::vector<node_id>{7, 6}));
    EXPECT_CALL(drop_records, drop_records(Ref(second), std::vector<node_id>{7, 6}));
    sut.merge_nodes(model, usages, 3, evaluations);
}

TEST_F(DagNodeMergerTest, EachTraceRecordLosesTheStepsOfTheRecordsDroppedUnderIt) {
    EXPECT_CALL(set_steps, set_steps(Ref(first_root), 18));
    EXPECT_CALL(set_steps, set_steps(Ref(second_root), 27));
    sut.merge_nodes(model, usages, 3, evaluations);
}
