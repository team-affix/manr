#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/reach_store.hpp"

namespace {

using listed_t = std::pair<expression*, node_id>;
using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

// Two expressions to list nodes of, and three helpers with expressions of their own. `listed_nodes` and
// `listed_calls` read the lists back in order.
struct ReachStoreTest : public ::testing::Test {
    reach_store sut;

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression other{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::shared_ptr<const function_definition> first = make_helper("first");
    std::shared_ptr<const function_definition> second = make_helper("second");
    std::shared_ptr<const function_definition> third = make_helper("third");

    static std::shared_ptr<const function_definition> make_helper(const char* name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name,
            .parameter_count = 0,
            .callable = {},
            .expression = std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}})});
    }
    std::vector<listed_t> listed_nodes() const {
        std::vector<listed_t> listed;
        for (size_t index = 0; index < sut.get_node_count(); ++index)
            listed.push_back(sut.get_node(index));
        return listed;
    }
    std::vector<listed_t> listed_calls() const {
        std::vector<listed_t> listed;
        for (size_t index = 0; index < sut.get_call_count(); ++index)
            listed.push_back(sut.get_call(index));
        return listed;
    }
};

}

TEST_F(ReachStoreTest, ANewStoreListsNothing) {
    EXPECT_EQ(sut.get_node_count(), 0u);
    EXPECT_EQ(sut.get_call_count(), 0u);
    EXPECT_TRUE(sut.get_helpers().empty());
    EXPECT_EQ(sut.get_callers(&model), 0u);
    EXPECT_FALSE(sut.get_parent(1).has_value());
}

TEST_F(ReachStoreTest, NodesAreListedInTheOrderTheyCome) {
    sut.insert_node(&model, 1);
    sut.insert_node(&other, 5);
    sut.insert_node(&model, 2);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&model, 1}, {&other, 5}, {&model, 2}}));
}

TEST_F(ReachStoreTest, AnErasedNodeIsReplacedByTheLastOne) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.insert_node(&other, 5);
    sut.insert_node(&other, 6);
    sut.erase_node(2);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&model, 1}, {&other, 6}, {&other, 5}}));
}

TEST_F(ReachStoreTest, ANodeMovedByAnErasureCanItselfBeErased) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.insert_node(&model, 3);
    sut.erase_node(1);
    sut.erase_node(3);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&model, 2}}));
}

TEST_F(ReachStoreTest, TheLastNodeErasedLeavesTheOthersInPlace) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.erase_node(2);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&model, 1}}));
    sut.erase_node(1);
    EXPECT_EQ(sut.get_node_count(), 0u);
}

TEST_F(ReachStoreTest, AnErasedNodeCanBeListedAgain) {
    sut.insert_node(&model, 1);
    sut.erase_node(1);
    sut.insert_node(&other, 1);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&other, 1}}));
}

TEST_F(ReachStoreTest, CallsAreListedApartFromNodes) {
    sut.insert_node(&model, 1);
    sut.insert_call(&model, 2);
    sut.insert_call(&other, 5);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&model, 1}}));
    EXPECT_EQ(listed_calls(), (std::vector<listed_t>{{&model, 2}, {&other, 5}}));
}

TEST_F(ReachStoreTest, AnErasedCallIsReplacedByTheLastOne) {
    sut.insert_call(&model, 1);
    sut.insert_call(&model, 2);
    sut.insert_call(&other, 5);
    sut.erase_call(1);
    EXPECT_EQ(listed_calls(), (std::vector<listed_t>{{&other, 5}, {&model, 2}}));
    sut.erase_call(2);
    EXPECT_EQ(listed_calls(), (std::vector<listed_t>{{&other, 5}}));
}

TEST_F(ReachStoreTest, ErasingACallLeavesTheNodeOfTheSameIdListed) {
    sut.insert_node(&model, 1);
    sut.insert_call(&model, 1);
    sut.erase_call(1);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&model, 1}}));
    EXPECT_EQ(sut.get_call_count(), 0u);
}

TEST_F(ReachStoreTest, TheCallersSetAreGivenBackPerExpression) {
    sut.set_callers(first->expression.get(), 2, first);
    sut.set_callers(&model, 1, nullptr);
    EXPECT_EQ(sut.get_callers(first->expression.get()), 2u);
    EXPECT_EQ(sut.get_callers(&model), 1u);
    EXPECT_EQ(sut.get_callers(second->expression.get()), 0u);
}

TEST_F(ReachStoreTest, AnExpressionSetToNoCallersHasNone) {
    sut.set_callers(first->expression.get(), 2, first);
    sut.set_callers(first->expression.get(), 0, first);
    EXPECT_EQ(sut.get_callers(first->expression.get()), 0u);
}

TEST_F(ReachStoreTest, AHelperIsListedOnceWhenItFirstHasCallers) {
    sut.set_callers(first->expression.get(), 1, first);
    sut.set_callers(second->expression.get(), 1, second);
    sut.set_callers(first->expression.get(), 2, first);
    EXPECT_EQ(sut.get_helpers(), (definitions_t{first, second}));
}

TEST_F(ReachStoreTest, AnExpressionSetWithNoDefinitionIsNoHelper) {
    sut.set_callers(&model, 1, nullptr);
    EXPECT_TRUE(sut.get_helpers().empty());
}

TEST_F(ReachStoreTest, AHelperLeftWithNoCallersIsUnlistedAndTheLastTakesItsPlace) {
    sut.set_callers(first->expression.get(), 1, first);
    sut.set_callers(second->expression.get(), 1, second);
    sut.set_callers(third->expression.get(), 1, third);
    sut.set_callers(first->expression.get(), 0, first);
    EXPECT_EQ(sut.get_helpers(), (definitions_t{third, second}));
    sut.set_callers(second->expression.get(), 0, second);
    EXPECT_EQ(sut.get_helpers(), (definitions_t{third}));
}

TEST_F(ReachStoreTest, AHelperMovedByAnUnlistingCanItselfBeUnlisted) {
    sut.set_callers(first->expression.get(), 1, first);
    sut.set_callers(second->expression.get(), 1, second);
    sut.set_callers(third->expression.get(), 1, third);
    sut.set_callers(first->expression.get(), 0, first);
    sut.set_callers(third->expression.get(), 0, third);
    EXPECT_EQ(sut.get_helpers(), (definitions_t{second}));
}

TEST_F(ReachStoreTest, AHelperUnlistedAndCalledAgainIsListedAgain) {
    sut.set_callers(first->expression.get(), 1, first);
    sut.set_callers(first->expression.get(), 0, first);
    sut.set_callers(first->expression.get(), 1, first);
    EXPECT_EQ(sut.get_helpers(), (definitions_t{first}));
}

TEST_F(ReachStoreTest, AHelperNeverListedSetToNoCallersStaysUnlisted) {
    sut.set_callers(first->expression.get(), 0, first);
    EXPECT_TRUE(sut.get_helpers().empty());
    EXPECT_EQ(sut.get_callers(first->expression.get()), 0u);
}

TEST_F(ReachStoreTest, AnUnlistedHelperIsNoLongerHeldByTheStore) {
    std::shared_ptr<const function_definition> held = make_helper("held");
    const expression* const held_expression = held->expression.get();
    const std::weak_ptr<const function_definition> watched = held;
    sut.set_callers(held_expression, 1, held);
    sut.set_callers(held_expression, 0, held);
    held.reset();
    EXPECT_TRUE(watched.expired());
}

TEST_F(ReachStoreTest, AParentSetIsGivenBack) {
    sut.set_parent(1, 2);
    sut.set_parent(3, 2);
    EXPECT_EQ(sut.get_parent(1), std::optional<node_id>(2));
    EXPECT_EQ(sut.get_parent(3), std::optional<node_id>(2));
}

TEST_F(ReachStoreTest, ANodeWithNoParentSetHasNone) {
    sut.set_parent(1, 2);
    EXPECT_FALSE(sut.get_parent(2).has_value());
}

TEST_F(ReachStoreTest, SettingAParentAgainReplacesIt) {
    sut.set_parent(1, 2);
    sut.set_parent(1, 7);
    EXPECT_EQ(sut.get_parent(1), std::optional<node_id>(7));
}

TEST_F(ReachStoreTest, AnErasedParentIsGoneAndTheOthersStay) {
    sut.set_parent(1, 2);
    sut.set_parent(3, 2);
    sut.erase_parent(1);
    EXPECT_FALSE(sut.get_parent(1).has_value());
    EXPECT_EQ(sut.get_parent(3), std::optional<node_id>(2));
}

TEST_F(ReachStoreTest, ErasingAParentNeverSetDoesNothing) {
    sut.erase_parent(4);
    EXPECT_FALSE(sut.get_parent(4).has_value());
}

TEST_F(ReachStoreTest, ParentsAreKeptApartFromTheNodeList) {
    sut.insert_node(&model, 1);
    sut.set_parent(1, 2);
    sut.erase_node(1);
    EXPECT_EQ(sut.get_parent(1), std::optional<node_id>(2));
    sut.erase_parent(1);
    sut.insert_node(&model, 1);
    EXPECT_FALSE(sut.get_parent(1).has_value());
}

TEST_F(ReachStoreTest, ANodeIsListedWithTheLeastHeat) {
    sut.insert_node(&model, 1);
    sut.insert_node(&other, 5);
    EXPECT_EQ(sut.get_heat(1), k_core_min_heat);
    EXPECT_EQ(sut.get_heat(5), k_core_min_heat);
}

TEST_F(ReachStoreTest, AHeatSetIsGivenBackForThatNodeAlone) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.set_heat(2, 17);
    EXPECT_EQ(sut.get_heat(2), 17u);
    EXPECT_EQ(sut.get_heat(1), k_core_min_heat);
}

TEST_F(ReachStoreTest, SettingAHeatAgainReplacesIt) {
    sut.insert_node(&model, 1);
    sut.set_heat(1, k_core_max_heat);
    sut.set_heat(1, 3);
    EXPECT_EQ(sut.get_heat(1), 3u);
}

TEST_F(ReachStoreTest, TheLeastAndTheMostHeatCanBeSet) {
    sut.insert_node(&model, 1);
    sut.set_heat(1, k_core_max_heat);
    EXPECT_EQ(sut.get_heat(1), k_core_max_heat);
    sut.set_heat(1, k_core_min_heat);
    EXPECT_EQ(sut.get_heat(1), k_core_min_heat);
}

TEST_F(ReachStoreTest, ANodeMovedByAnErasureKeepsItsHeat) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.insert_node(&other, 5);
    sut.set_heat(1, 4);
    sut.set_heat(2, 8);
    sut.set_heat(5, 16);
    sut.erase_node(1);
    EXPECT_EQ(listed_nodes(), (std::vector<listed_t>{{&other, 5}, {&model, 2}}));
    EXPECT_EQ(sut.get_heat(5), 16u);
    EXPECT_EQ(sut.get_heat(2), 8u);
}

TEST_F(ReachStoreTest, AnErasedNodeListedAgainHasTheLeastHeat) {
    sut.insert_node(&model, 1);
    sut.set_heat(1, k_core_max_heat);
    sut.erase_node(1);
    sut.insert_node(&model, 1);
    EXPECT_EQ(sut.get_heat(1), k_core_min_heat);
}

TEST_F(ReachStoreTest, ANodeListedAfterAnErasureHasTheLeastHeat) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.set_heat(1, 8);
    sut.set_heat(2, 32);
    sut.erase_node(2);
    sut.insert_node(&model, 3);
    EXPECT_EQ(sut.get_heat(1), 8u);
    EXPECT_EQ(sut.get_heat(3), k_core_min_heat);
}

TEST_F(ReachStoreTest, AHeatBelowTheLeastOrAboveTheMostIsRefused) {
    sut.insert_node(&model, 1);
    sut.set_heat(1, 5);
    EXPECT_THROW(sut.set_heat(1, k_core_min_heat - 1), std::logic_error);
    EXPECT_THROW(sut.set_heat(1, k_core_max_heat + 1), std::logic_error);
    EXPECT_EQ(sut.get_heat(1), 5u);
}

TEST_F(ReachStoreTest, ANodeNeverListedIsNotHad) {
    sut.insert_node(&model, 1);
    EXPECT_FALSE(sut.has_node(2));
}

TEST_F(ReachStoreTest, AListedNodeIsHadWhicheverExpressionItIsIn) {
    sut.insert_node(&model, 1);
    sut.insert_node(&other, 5);
    EXPECT_TRUE(sut.has_node(1));
    EXPECT_TRUE(sut.has_node(5));
}

TEST_F(ReachStoreTest, AnErasedNodeIsNoLongerHadButTheNodeMovedInItsPlaceIs) {
    sut.insert_node(&model, 1);
    sut.insert_node(&model, 2);
    sut.insert_node(&other, 5);
    sut.erase_node(1);
    EXPECT_FALSE(sut.has_node(1));
    EXPECT_TRUE(sut.has_node(2));
    EXPECT_TRUE(sut.has_node(5));
}

TEST_F(ReachStoreTest, ANodeListedAgainAfterItsErasureIsHad) {
    sut.insert_node(&model, 1);
    sut.erase_node(1);
    sut.insert_node(&other, 1);
    EXPECT_TRUE(sut.has_node(1));
}
