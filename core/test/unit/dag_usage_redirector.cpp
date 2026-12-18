#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_usage_redirector.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockEraseUsage {
    MOCK_METHOD(void, erase_usage, (node_id, dag_usage));
};
struct MockInsertUsage {
    MOCK_METHOD(void, insert_usage, (node_id, dag_usage));
};
struct MockTryFreeNode {
    MOCK_METHOD(std::vector<node_id>, try_free_node, (expression&, node_id));
};

// Syntax over 1 = p0 and 2 = p1: 3 = g(1) and 4 = g(2), read by 5 = f(3, 1) and 6 = f(4, 1), the roots, in that
// order. Usages are kept in a map the mocks read and write, as the store would; a freed node is freed alone.
struct DagUsageRedirectorTest : public ::testing::Test {
    NiceMock<MockEraseUsage> erase_usage;
    NiceMock<MockInsertUsage> insert_usage;
    NiceMock<MockTryFreeNode> try_free_node;
    dag_usage_redirector<NiceMock<MockEraseUsage>, NiceMock<MockInsertUsage>, NiceMock<MockTryFreeNode>> sut{
        erase_usage, insert_usage, try_free_node};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression e{.parameter_count = 2, .roots = {5, 6}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages;

    void SetUp() override {
        e.nodes.emplace(1, node{.content = node::param{.index = 0}});
        e.nodes.emplace(2, node{.content = node::param{.index = 1}});
        e.nodes.emplace(3, node{.content = node::call{.definition = g, .children = {1}}});
        e.nodes.emplace(4, node{.content = node::call{.definition = g, .children = {2}}});
        e.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {3, 1}}});
        e.nodes.emplace(6, node{.content = node::call{.definition = f, .children = {4, 1}}});
        usages[1] = {dag_usage{.parent = 3, .slot = 0}, dag_usage{.parent = 5, .slot = 1},
                     dag_usage{.parent = 6, .slot = 1}};
        usages[2] = {dag_usage{.parent = 4, .slot = 0}};
        usages[3] = {dag_usage{.parent = 5, .slot = 0}};
        usages[4] = {dag_usage{.parent = 6, .slot = 0}};
        usages[5] = {dag_usage{.parent = std::nullopt, .slot = 0}};
        usages[6] = {dag_usage{.parent = std::nullopt, .slot = 1}};
        ON_CALL(erase_usage, erase_usage(_, _)).WillByDefault([this](node_id id, dag_usage usage) {
            usages.at(id).erase(usage);
        });
        ON_CALL(insert_usage, insert_usage(_, _)).WillByDefault([this](node_id id, dag_usage usage) {
            usages[id].insert(usage);
        });
        ON_CALL(try_free_node, try_free_node(_, _)).WillByDefault([this](expression& freed, node_id id) {
            if (!usages.at(id).empty()) return std::vector<node_id>();
            freed.nodes.erase(id);
            return std::vector<node_id>{id};
        });
    }
};

}

TEST_F(DagUsageRedirectorTest, ARootSlotIsPointedAtTheNewNodeAndTheNodeLeftIsFreed) {
    EXPECT_EQ(sut.redirect_usages(e, {dag_usage{.parent = std::nullopt, .slot = 1}}, 5), (std::vector<node_id>{6}));
    EXPECT_EQ(e.roots, (std::vector<node_id>{5, 5}));
    EXPECT_EQ(usages.at(5), (std::set<dag_usage>{dag_usage{.parent = std::nullopt, .slot = 0},
                                                 dag_usage{.parent = std::nullopt, .slot = 1}}));
}

TEST_F(DagUsageRedirectorTest, AParentKeepsItsIdAndItsOtherChildren) {
    EXPECT_EQ(sut.redirect_usages(e, {dag_usage{.parent = 5, .slot = 1}}, 2), (std::vector<node_id>{}));
    EXPECT_EQ(e.nodes.at(5), (node{.content = node::call{.definition = f, .children = {3, 2}}}));
    EXPECT_TRUE(usages.at(2).contains(dag_usage{.parent = 5, .slot = 1}));
    EXPECT_FALSE(usages.at(1).contains(dag_usage{.parent = 5, .slot = 1}));
}

// 6 = f(4, 1) becomes f(3, 1), the content 5 has: nothing is interned, so both stay, now sharing 3.
TEST_F(DagUsageRedirectorTest, AParentMadeEqualToAnotherNodeStaysANodeOfItsOwn) {
    EXPECT_CALL(try_free_node, try_free_node(_, 4));
    EXPECT_EQ(sut.redirect_usages(e, {dag_usage{.parent = 6, .slot = 0}}, 3), (std::vector<node_id>{4}));
    EXPECT_EQ(e.roots, (std::vector<node_id>{5, 6}));
    EXPECT_EQ(e.nodes.at(6), e.nodes.at(5));
    EXPECT_EQ(usages.at(3).size(), 2u);
}

TEST_F(DagUsageRedirectorTest, EveryUsageOfANodeIsTakenAtOnceAndTheNodeIsFreedOnce) {
    const std::set<dag_usage> taken = usages.at(1);
    EXPECT_CALL(try_free_node, try_free_node(_, 1)).Times(1);
    EXPECT_EQ(sut.redirect_usages(e, std::vector<dag_usage>(taken.begin(), taken.end()), 2),
              (std::vector<node_id>{1}));
    EXPECT_EQ(e.nodes.at(3), (node{.content = node::call{.definition = g, .children = {2}}}));
    EXPECT_EQ(e.nodes.at(5), (node{.content = node::call{.definition = f, .children = {3, 2}}}));
    EXPECT_EQ(e.nodes.at(6), (node{.content = node::call{.definition = f, .children = {4, 2}}}));
    EXPECT_EQ(usages.at(2).size(), 4u);
}
