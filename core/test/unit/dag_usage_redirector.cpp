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

struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockEraseUsage {
    MOCK_METHOD(void, erase_usage, (node_id, dag_usage));
};
struct MockInsertUsage {
    MOCK_METHOD(void, insert_usage, (node_id, dag_usage));
};
struct MockFindNode {
    MOCK_METHOD(std::optional<node_id>, find_node, (const expression*, const node&), (const));
};
struct MockInsertContent {
    MOCK_METHOD(void, insert_content, (const expression*, const node&, node_id));
};
struct MockEraseContent {
    MOCK_METHOD(void, erase_content, (const expression*, const node&));
};
struct MockTryFreeNode {
    MOCK_METHOD(std::vector<node_id>, try_free_node, (expression&, node_id));
};

// Syntax over 1 = p0 and 2 = p1: 3 = g(1) and 4 = g(2), read by 5 = f(3, 1) and 6 = f(4, 1), the roots, in that
// order. Usages and the node holding each content are kept in maps the mocks read and write, as the store would; a
// freed node is freed alone.
struct DagUsageRedirectorTest : public ::testing::Test {
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockEraseUsage> erase_usage;
    NiceMock<MockInsertUsage> insert_usage;
    NiceMock<MockFindNode> find_node;
    NiceMock<MockInsertContent> insert_content;
    NiceMock<MockEraseContent> erase_content;
    NiceMock<MockTryFreeNode> try_free_node;
    dag_usage_redirector<NiceMock<MockGetUsages>, NiceMock<MockEraseUsage>, NiceMock<MockInsertUsage>,
                         NiceMock<MockFindNode>, NiceMock<MockInsertContent>, NiceMock<MockEraseContent>,
                         NiceMock<MockTryFreeNode>>
        sut{get_usages, erase_usage, insert_usage, find_node, insert_content, erase_content, try_free_node};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression e{.parameter_count = 2, .roots = {5, 6}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages;
    std::map<node, node_id> holders;

    void SetUp() override {
        e.nodes.emplace(1, node{.content = node::param{.index = 0}});
        e.nodes.emplace(2, node{.content = node::param{.index = 1}});
        e.nodes.emplace(3, node{.content = node::call{.definition = g, .children = {1}}});
        e.nodes.emplace(4, node{.content = node::call{.definition = g, .children = {2}}});
        e.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {3, 1}}});
        e.nodes.emplace(6, node{.content = node::call{.definition = f, .children = {4, 1}}});
        for (const auto& [id, held] : e.nodes)
            holders.emplace(held, id);
        usages[1] = {dag_usage{.parent = 3, .slot = 0}, dag_usage{.parent = 5, .slot = 1},
                     dag_usage{.parent = 6, .slot = 1}};
        usages[2] = {dag_usage{.parent = 4, .slot = 0}};
        usages[3] = {dag_usage{.parent = 5, .slot = 0}};
        usages[4] = {dag_usage{.parent = 6, .slot = 0}};
        usages[5] = {dag_usage{.parent = std::nullopt, .slot = 0}};
        usages[6] = {dag_usage{.parent = std::nullopt, .slot = 1}};
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(erase_usage, erase_usage(_, _)).WillByDefault([this](node_id id, dag_usage usage) {
            usages.at(id).erase(usage);
        });
        ON_CALL(insert_usage, insert_usage(_, _)).WillByDefault([this](node_id id, dag_usage usage) {
            usages[id].insert(usage);
        });
        ON_CALL(find_node, find_node(_, _)).WillByDefault([this](const expression*, const node& content) {
            const auto held = holders.find(content);
            return held == holders.end() ? std::optional<node_id>() : std::optional<node_id>(held->second);
        });
        ON_CALL(insert_content, insert_content(_, _, _)).WillByDefault(
            [this](const expression*, const node& content, node_id id) { holders.emplace(content, id); });
        ON_CALL(erase_content, erase_content(_, _)).WillByDefault(
            [this](const expression*, const node& content) { holders.erase(content); });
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

TEST_F(DagUsageRedirectorTest, AParentWithNewContentKeepsItsIdUnderIt) {
    EXPECT_EQ(sut.redirect_usages(e, {dag_usage{.parent = 5, .slot = 1}}, 2), (std::vector<node_id>{}));
    const node changed{.content = node::call{.definition = f, .children = {3, 2}}};
    EXPECT_EQ(e.nodes.at(5), changed);
    EXPECT_EQ(holders.at(changed), 5u);
    EXPECT_FALSE(holders.contains(node{.content = node::call{.definition = f, .children = {3, 1}}}));
    EXPECT_TRUE(usages.at(2).contains(dag_usage{.parent = 5, .slot = 1}));
    EXPECT_FALSE(usages.at(1).contains(dag_usage{.parent = 5, .slot = 1}));
}

TEST_F(DagUsageRedirectorTest, AParentMadeEqualToAnotherNodeMergesIntoItAndBothGo) {
    EXPECT_CALL(try_free_node, try_free_node(_, 4));
    EXPECT_CALL(try_free_node, try_free_node(_, 6));
    EXPECT_EQ(sut.redirect_usages(e, {dag_usage{.parent = 6, .slot = 0}}, 3), (std::vector<node_id>{6, 4}));
    EXPECT_EQ(e.roots, (std::vector<node_id>{5, 5}));
    EXPECT_EQ(holders.at(e.nodes.at(5)), 5u);
}

// Every read of p0 becomes a read of p1: g(1) becomes g(2) and merges into 4, which makes 5 f(4, 2); 6 becomes f(4, 2)
// too, after 5 has been interned again by the deeper merge, and merges into it.
TEST_F(DagUsageRedirectorTest, EveryUsageOfANodeIsTakenAtOnceAndMergesCascadeThroughAParentChangedTwice) {
    const std::set<dag_usage> taken = usages.at(1);
    sut.redirect_usages(e, std::vector<dag_usage>(taken.begin(), taken.end()), 2);
    EXPECT_FALSE(e.nodes.contains(1));
    EXPECT_FALSE(e.nodes.contains(3));
    EXPECT_FALSE(e.nodes.contains(6));
    const node merged{.content = node::call{.definition = f, .children = {4, 2}}};
    EXPECT_EQ(e.nodes.at(5), merged);
    EXPECT_EQ(holders.at(merged), 5u);
    EXPECT_EQ(e.roots, (std::vector<node_id>{5, 5}));
}
