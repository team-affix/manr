#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_node_freer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockUnindexCall {
    MOCK_METHOD(void, unindex_call, (expression&, node_id));
};
struct MockEraseNode {
    MOCK_METHOD(void, erase_node, (node_id));
};
struct MockEraseUsage {
    MOCK_METHOD(void, erase_usage, (node_id, dag_usage));
};

// Syntax 3 = f(2, 2) over 2 = g(1) over 1 = p0, and 4 = g(1), a root with the same content as 2. Each node's usages
// are what `usages` holds, which the erased usages update.
struct DagNodeFreerTest : public ::testing::Test {
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockUnindexCall> unindex_call;
    NiceMock<MockEraseNode> erase_node;
    NiceMock<MockEraseUsage> erase_usage;
    dag_node_freer<NiceMock<MockGetUsages>, NiceMock<MockUnindexCall>, NiceMock<MockEraseNode>,
                   NiceMock<MockEraseUsage>>
        sut{get_usages, unindex_call, erase_node, erase_usage};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression freed{.parameter_count = 1, .roots = {3}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages;

    void SetUp() override {
        freed.nodes.emplace(1, node{.content = node::param{.index = 0}});
        freed.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
        freed.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 2}}});
        freed.nodes.emplace(4, node{.content = node::call{.definition = g, .children = {1}}});
        usages[1] = {dag_usage{.parent = 2, .slot = 0}, dag_usage{.parent = 4, .slot = 0}};
        usages[2] = {dag_usage{.parent = 3, .slot = 0}, dag_usage{.parent = 3, .slot = 1}};
        usages[3] = {};
        usages[4] = {dag_usage{.parent = std::nullopt, .slot = 1}};
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(erase_usage, erase_usage(_, _)).WillByDefault([this](node_id id, dag_usage usage) {
            usages.at(id).erase(usage);
        });
    }
};

}

TEST_F(DagNodeFreerTest, AUsedNodeIsLeftAlone) {
    EXPECT_CALL(erase_node, erase_node(_)).Times(0);
    EXPECT_CALL(unindex_call, unindex_call(_, _)).Times(0);
    EXPECT_TRUE(sut.try_free_node(freed, 4).empty());
    EXPECT_TRUE(freed.nodes.contains(4));
}

TEST_F(DagNodeFreerTest, AnUnusedNodeGoesWithWhatOnlyItUsedEachBeforeItsChildren) {
    EXPECT_CALL(erase_node, erase_node(3));
    EXPECT_CALL(erase_node, erase_node(2));
    EXPECT_CALL(erase_node, erase_node(1)).Times(0);
    EXPECT_EQ(sut.try_free_node(freed, 3), (std::vector<node_id>{3, 2}));
    EXPECT_FALSE(freed.nodes.contains(3));
    EXPECT_FALSE(freed.nodes.contains(2));
    EXPECT_EQ(usages.at(1), (std::set<dag_usage>{dag_usage{.parent = 4, .slot = 0}}));
}

TEST_F(DagNodeFreerTest, AChildReadInTwoSlotsLosesBothUsages) {
    EXPECT_CALL(erase_usage, erase_usage(2, dag_usage{.parent = 3, .slot = 0}));
    EXPECT_CALL(erase_usage, erase_usage(2, dag_usage{.parent = 3, .slot = 1}));
    EXPECT_CALL(erase_usage, erase_usage(1, dag_usage{.parent = 2, .slot = 0}));
    sut.try_free_node(freed, 3);
}

TEST_F(DagNodeFreerTest, EachFreedNodesCallIsUnindexedWhileItIsStillInTheExpression) {
    ::testing::InSequence ordered;
    EXPECT_CALL(unindex_call, unindex_call(::testing::Ref(freed), 3)).WillOnce([this](expression& e, node_id id) {
        EXPECT_TRUE(e.nodes.contains(id));
    });
    EXPECT_CALL(erase_node, erase_node(3));
    EXPECT_CALL(unindex_call, unindex_call(::testing::Ref(freed), 2)).WillOnce([this](expression& e, node_id id) {
        EXPECT_TRUE(e.nodes.contains(id));
    });
    EXPECT_CALL(erase_node, erase_node(2));
    sut.try_free_node(freed, 3);
}
