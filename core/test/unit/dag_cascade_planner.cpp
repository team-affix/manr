#include <map>
#include <memory>
#include <set>
#include <unordered_map>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_cascade_planner.hpp"
#include "value_objects/dag_usage.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};

// Shared syntax over 1 = p0: 2 = g(1), 3 = f(2, 2), 4 = h(1), a call of the helper `h`, and 5 = f(3, 4), the one
// root. The helper h(x) = g(x) has two nodes and one call, 4, unless a test says otherwise; it calls no helper.
struct DagCascadePlannerTest : public ::testing::Test {
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockGetCallers> get_callers;
    dag_cascade_planner<NiceMock<MockGetUsages>, NiceMock<MockGetCallers>> sut{get_usages, get_callers};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> body = std::make_shared<expression>(
        expression{.parameter_count = 1, .roots = {2}, .nodes = {}});
    std::shared_ptr<const function_definition> h = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = body});
    expression e{.parameter_count = 1, .roots = {5}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages;
    dag_simulation simulated{.usage_changes = {}, .callers = {}};
    dag_write_plan planned{.added = 0, .freed = {}, .reused = {}, .helper_nodes_added = 0, .helper_nodes_freed = 0};

    void SetUp() override {
        body->nodes.emplace(1, node{.content = node::param{.index = 0}});
        body->nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
        e.nodes.emplace(1, node{.content = node::param{.index = 0}});
        e.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
        e.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 2}}});
        e.nodes.emplace(4, node{.content = node::call{.definition = h, .children = {1}}});
        e.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {3, 4}}});
        usages[1] = {dag_usage{.parent = 2, .slot = 0}, dag_usage{.parent = 4, .slot = 0}};
        usages[2] = {dag_usage{.parent = 3, .slot = 0}, dag_usage{.parent = 3, .slot = 1}};
        usages[3] = {dag_usage{.parent = 5, .slot = 0}};
        usages[4] = {dag_usage{.parent = 5, .slot = 1}};
        usages[5] = {dag_usage{.parent = std::nullopt, .slot = 0}};
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(get_callers, get_callers(body.get())).WillByDefault(Return(1));
    }
};

}

TEST_F(DagCascadePlannerTest, ANodeStillUsedFreesNothing) {
    simulated.usage_changes[3] = 1;
    sut.plan_cascade(e, 3, simulated, planned);
    EXPECT_TRUE(planned.freed.empty());
}

// 3 loses its one usage: it goes, and 2, which only 3 read, in both its slots, goes once; 1 is still read by 4.
TEST_F(DagCascadePlannerTest, AChildReadInTwoSlotsIsFreedOnceWhenBothGo) {
    simulated.usage_changes[3] = -1;
    sut.plan_cascade(e, 3, simulated, planned);
    EXPECT_EQ(planned.freed, (std::vector<node_id>{3, 2}));
    EXPECT_EQ(simulated.usage_changes.at(1), -1);
}

// The root loses its usage: everything goes, each node once, and with 4 the helper's last call, so its 2 nodes.
TEST_F(DagCascadePlannerTest, FreeingCascadesThroughEveryNodeLeftUnusedAndFreesAHelperWithNoCallLeft) {
    simulated.usage_changes[5] = -1;
    sut.plan_cascade(e, 5, simulated, planned);
    EXPECT_EQ(std::multiset<node_id>(planned.freed.begin(), planned.freed.end()),
              (std::multiset<node_id>{5, 4, 3, 2, 1}));
    EXPECT_EQ(planned.helper_nodes_freed, 2u);
    EXPECT_EQ(simulated.callers.at(body.get()), 0);
}

TEST_F(DagCascadePlannerTest, AHelperWithAnotherCallLeftIsNotFreed) {
    ON_CALL(get_callers, get_callers(body.get())).WillByDefault(Return(2));
    simulated.usage_changes[4] = -1;
    sut.plan_cascade(e, 4, simulated, planned);
    EXPECT_EQ(planned.freed, (std::vector<node_id>{4}));
    EXPECT_EQ(planned.helper_nodes_freed, 0u);
    EXPECT_EQ(simulated.callers.at(body.get()), 1);
}

// The write already took a call of h away, as the simulation says, so this last one frees it.
TEST_F(DagCascadePlannerTest, TheSimulatedCallersCountOverWhatIsListed) {
    ON_CALL(get_callers, get_callers(body.get())).WillByDefault(Return(2));
    simulated.callers[body.get()] = 1;
    simulated.usage_changes[4] = -1;
    sut.plan_cascade(e, 4, simulated, planned);
    EXPECT_EQ(planned.helper_nodes_freed, 2u);
}
