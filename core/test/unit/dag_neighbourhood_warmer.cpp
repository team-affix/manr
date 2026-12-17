#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_neighbourhood_warmer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockSetHeat {
    MOCK_METHOD(void, set_heat, (node_id, size_t));
};

// Shared syntax read upwards: 1 is read by 2 and 3, both read by 4 (twice by 3), 4 by 5, and 5 by a root slot. Each
// warmed node is noted.
struct DagNeighbourhoodWarmerTest : public ::testing::Test {
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockSetHeat> set_heat;
    expression model{.parameter_count = 1, .roots = {5}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages{
        {1, {dag_usage{.parent = 2, .slot = 0}, dag_usage{.parent = 3, .slot = 0}}},
        {2, {dag_usage{.parent = 4, .slot = 0}}},
        {3, {dag_usage{.parent = 4, .slot = 1}, dag_usage{.parent = 4, .slot = 2}}},
        {4, {dag_usage{.parent = 5, .slot = 0}}},
        {5, {dag_usage{.parent = std::nullopt, .slot = 0}}}};
    std::vector<node_id> warmed;

    void SetUp() override {
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(set_heat, set_heat(_, _)).WillByDefault([this](node_id id, size_t heat) {
            EXPECT_EQ(heat, k_core_max_heat);
            warmed.push_back(id);
        });
    }
};

}

TEST_F(DagNeighbourhoodWarmerTest, EveryNodeAboveThroughEveryUsageIsWarmedOnceNearestFirst) {
    dag_neighbourhood_warmer<NiceMock<MockGetUsages>, NiceMock<MockSetHeat>> sut{get_usages, set_heat};
    sut.warm_neighbourhood(model, 1);
    EXPECT_EQ(warmed, (std::vector<node_id>{1, 2, 3, 4, 5}));
}

TEST_F(DagNeighbourhoodWarmerTest, NoNodeHigherThanTheDepthIsWarmed) {
    dag_neighbourhood_warmer<NiceMock<MockGetUsages>, NiceMock<MockSetHeat>> sut{get_usages, set_heat, 1};
    sut.warm_neighbourhood(model, 1);
    EXPECT_EQ(warmed, (std::vector<node_id>{1, 2, 3}));
}

TEST_F(DagNeighbourhoodWarmerTest, NoMoreThanTheLimitAreWarmed) {
    dag_neighbourhood_warmer<NiceMock<MockGetUsages>, NiceMock<MockSetHeat>> sut{get_usages, set_heat, 6, 2};
    sut.warm_neighbourhood(model, 1);
    EXPECT_EQ(warmed, (std::vector<node_id>{1, 2}));
}
