#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_gain_finder.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockPlanWrite {
    MOCK_METHOD(std::optional<dag_write_plan>, plan_write,
                (const traced_cut&, const std::vector<dag_usage>&, const function_definition&), (const));
};

struct DagGainFinderTest : public ::testing::Test {
    NiceMock<MockPlanWrite> plan_write;
    dag_gain_finder<NiceMock<MockPlanWrite>> sut{plan_write};
    expression model{.parameter_count = 1, .roots = {0}, .nodes = {}};
    traced_cut traced{.cut = cut{.expression = &model, .root = 0, .frontier = {}},
                      .region = cut_region{.interior = {0}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    function_definition candidate{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr};
};

}

TEST_F(DagGainFinderTest, TheGainIsTheNodesFreedLessThoseAddedCountingTheHelpersBroughtAndFreed) {
    EXPECT_CALL(plan_write, plan_write(Ref(traced), usages, Ref(candidate)))
        .WillOnce(Return(dag_write_plan{
            .added = 2, .freed = {4, 5, 6}, .reused = {7}, .helper_nodes_added = 3, .helper_nodes_freed = 5}));
    EXPECT_EQ(sut.find_gain(traced, usages, candidate), std::optional<long long>(3));
}

TEST_F(DagGainFinderTest, AWriteThatGrowsTheModelHasANegativeGain) {
    ON_CALL(plan_write, plan_write(_, _, _))
        .WillByDefault(Return(dag_write_plan{
            .added = 1, .freed = {}, .reused = {}, .helper_nodes_added = 4, .helper_nodes_freed = 0}));
    EXPECT_EQ(sut.find_gain(traced, usages, candidate), std::optional<long long>(-5));
}

TEST_F(DagGainFinderTest, NoPlanIsNoGain) {
    ON_CALL(plan_write, plan_write(_, _, _)).WillByDefault(Return(std::nullopt));
    EXPECT_EQ(sut.find_gain(traced, usages, candidate), std::nullopt);
}
