#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_syntax_store.hpp"

namespace {

// Two expressions.
struct DagSyntaxStoreTest : public ::testing::Test {
    dag_syntax_store sut;
    expression first{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression second{.parameter_count = 1, .roots = {}, .nodes = {}};
};

}

TEST_F(DagSyntaxStoreTest, AListedNodeIsDrawnByItsPositionAndStartsCold) {
    sut.insert_node(&first, 1);
    sut.insert_node(&second, 2);
    EXPECT_EQ(sut.get_node_count(), 2u);
    EXPECT_EQ(sut.get_node(0), std::make_pair(&first, node_id{1}));
    EXPECT_EQ(sut.get_node(1), std::make_pair(&second, node_id{2}));
    EXPECT_EQ(sut.get_heat(1), k_core_min_heat);
}

TEST_F(DagSyntaxStoreTest, AnErasedNodeLeavesItsPlaceToTheLastOneWithItsHeat) {
    sut.insert_node(&first, 1);
    sut.insert_node(&first, 2);
    sut.insert_node(&second, 3);
    sut.set_heat(3, k_core_max_heat);
    sut.erase_node(1);
    EXPECT_EQ(sut.get_node_count(), 2u);
    EXPECT_EQ(sut.get_node(0), std::make_pair(&second, node_id{3}));
    EXPECT_EQ(sut.get_heat(3), k_core_max_heat);
    EXPECT_EQ(sut.get_heat(2), k_core_min_heat);
}

TEST_F(DagSyntaxStoreTest, UsagesAreKeptPerNode) {
    sut.insert_node(&first, 1);
    sut.insert_node(&first, 2);
    sut.insert_usage(1, dag_usage{.parent = 2, .slot = 0});
    sut.insert_usage(1, dag_usage{.parent = 2, .slot = 1});
    sut.insert_usage(2, dag_usage{.parent = std::nullopt, .slot = 0});
    EXPECT_EQ(sut.get_usages(1),
              (std::set<dag_usage>{dag_usage{.parent = 2, .slot = 0}, dag_usage{.parent = 2, .slot = 1}}));
    sut.erase_usage(1, dag_usage{.parent = 2, .slot = 0});
    EXPECT_EQ(sut.get_usages(1), (std::set<dag_usage>{dag_usage{.parent = 2, .slot = 1}}));
    EXPECT_EQ(sut.get_usages(2), (std::set<dag_usage>{dag_usage{.parent = std::nullopt, .slot = 0}}));
}

TEST_F(DagSyntaxStoreTest, ThereAreNoHelpersYet) {
    EXPECT_TRUE(sut.get_helpers().empty());
}

TEST_F(DagSyntaxStoreTest, ANodeIsHadFromItsListingUntilItsErasure) {
    EXPECT_FALSE(sut.has_node(1));
    sut.insert_node(&first, 1);
    EXPECT_TRUE(sut.has_node(1));
    sut.erase_node(1);
    EXPECT_FALSE(sut.has_node(1));
}

TEST_F(DagSyntaxStoreTest, AnErasedCallLeavesItsPlaceToTheLastOne) {
    sut.insert_call(&first, 1);
    sut.insert_call(&second, 2);
    sut.insert_call(&first, 3);
    sut.erase_call(1);
    ASSERT_EQ(sut.get_call_count(), 2u);
    EXPECT_EQ(sut.get_call(0), std::make_pair(&first, node_id{3}));
    EXPECT_EQ(sut.get_call(1), std::make_pair(&second, node_id{2}));
}

TEST_F(DagSyntaxStoreTest, AnExpressionWithNoCallersSetHasNone) {
    EXPECT_EQ(sut.get_callers(&first), 0u);
    sut.set_callers(&first, 2, nullptr);
    EXPECT_EQ(sut.get_callers(&first), 2u);
    sut.set_callers(&first, 0, nullptr);
    EXPECT_EQ(sut.get_callers(&first), 0u);
}

TEST_F(DagSyntaxStoreTest, AHelperIsListedWhileItHasCallersAndTheModelNever) {
    const auto helper = [](expression& body) {
        return std::make_shared<const function_definition>(function_definition{
            .name = "h", .parameter_count = 1, .callable = {},
            .expression = std::shared_ptr<expression>(std::shared_ptr<expression>(), &body)});
    };
    const std::shared_ptr<const function_definition> first_helper = helper(first);
    const std::shared_ptr<const function_definition> second_helper = helper(second);
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    sut.set_callers(&model, 1, nullptr);
    sut.set_callers(&first, 1, first_helper);
    sut.set_callers(&second, 1, second_helper);
    sut.set_callers(&first, 2, first_helper);
    EXPECT_EQ(sut.get_helpers(), (std::vector<std::shared_ptr<const function_definition>>{first_helper,
                                                                                          second_helper}));
    sut.set_callers(&first, 0, first_helper);
    EXPECT_EQ(sut.get_helpers(), (std::vector<std::shared_ptr<const function_definition>>{second_helper}));
}

TEST_F(DagSyntaxStoreTest, AClearedStoreListsNothingAndTakesTheSameNodesAgain) {
    const std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {},
                            .expression = std::shared_ptr<expression>(std::shared_ptr<expression>(), &second)});
    sut.insert_node(&first, 1);
    sut.set_heat(1, k_core_max_heat);
    sut.insert_usage(1, dag_usage{.parent = std::nullopt, .slot = 0});
    sut.insert_call(&first, 1);
    sut.set_callers(&first, 1, nullptr);
    sut.set_callers(&second, 1, helper);
    sut.clear();
    EXPECT_EQ(sut.get_node_count(), 0u);
    EXPECT_FALSE(sut.has_node(1));
    EXPECT_EQ(sut.get_call_count(), 0u);
    EXPECT_EQ(sut.get_callers(&first), 0u);
    EXPECT_TRUE(sut.get_helpers().empty());
    sut.insert_node(&first, 1);
    sut.insert_call(&first, 1);
    EXPECT_EQ(sut.get_heat(1), k_core_min_heat);
    EXPECT_TRUE(sut.get_usages(1).empty());
    EXPECT_EQ(sut.get_call(0), std::make_pair(&first, node_id{1}));
}

#ifdef DEBUG
TEST_F(DagSyntaxStoreTest, ANodeStillUsedCannotBeErased) {
    sut.insert_node(&first, 1);
    sut.insert_usage(1, dag_usage{.parent = std::nullopt, .slot = 0});
    EXPECT_THROW(sut.erase_node(1), std::logic_error);
}

TEST_F(DagSyntaxStoreTest, ACallInsertedTwiceIsRejected) {
    sut.insert_call(&first, 1);
    EXPECT_THROW(sut.insert_call(&first, 1), std::logic_error);
}

TEST_F(DagSyntaxStoreTest, AUsageInsertedTwiceIsRejected) {
    sut.insert_node(&first, 1);
    sut.insert_usage(1, dag_usage{.parent = 2, .slot = 0});
    EXPECT_THROW(sut.insert_usage(1, dag_usage{.parent = 2, .slot = 0}), std::logic_error);
}
#endif
