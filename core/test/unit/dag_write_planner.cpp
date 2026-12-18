#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_write_planner.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockReadInputs {
    MOCK_METHOD(std::vector<dag_input>, read_inputs, (const expression&, const cut_region&), (const));
};
struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};
struct MockPlanCascade {
    MOCK_METHOD(void, plan_cascade, (const expression&, node_id, dag_simulation&, dag_write_plan&), (const));
};

// Shared syntax over 1 = p0 and 2 = p1: 3 = g(1), 4 = f(3, 2) and 5 = f(4, 3), the one root; 3 is read by 4 and 5.
// The cut is rooted at 4, with 2 its one edge and its interior 4 and 3 reading the arguments: its inputs are 2, then
// p0 and p1. No helper has a call. The cascade, by default, records the
// simulation it is handed and frees what `cascade_frees` names.
struct DagWritePlannerTest : public ::testing::Test {
    NiceMock<MockReadInputs> read_inputs;
    NiceMock<MockGetCallers> get_callers;
    NiceMock<MockPlanCascade> plan_cascade;
    dag_write_planner<NiceMock<MockReadInputs>, NiceMock<MockGetCallers>, NiceMock<MockPlanCascade>> sut{
        read_inputs, get_callers, plan_cascade};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression e{.parameter_count = 2, .roots = {5}, .nodes = {}};
    std::unordered_map<node_id, long long> cascaded_changes;
    std::vector<node_id> cascade_frees;
    traced_cut traced{.cut = cut{.expression = &e, .root = 4, .frontier = {2}},
                      .region = cut_region{.interior = {4, 3, 1}, .edges = {2}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 3},
                      .rows = {}};
    std::vector<dag_usage> root_usages{dag_usage{.parent = 5, .slot = 0}};

    void SetUp() override {
        e.nodes.emplace(1, node{.content = node::param{.index = 0}});
        e.nodes.emplace(2, node{.content = node::param{.index = 1}});
        e.nodes.emplace(3, node{.content = node::call{.definition = g, .children = {1}}});
        e.nodes.emplace(4, node{.content = node::call{.definition = f, .children = {3, 2}}});
        e.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {4, 3}}});
        ON_CALL(read_inputs, read_inputs(_, _)).WillByDefault([this](const expression&, const cut_region&) {
            return std::vector<dag_input>{dag_input{.source = node_id{2}},
                                          dag_input{.source = node::param{.index = 0}},
                                          dag_input{.source = node::param{.index = 1}}};
        });
        ON_CALL(get_callers, get_callers(_)).WillByDefault(::testing::Return(0));
        ON_CALL(plan_cascade, plan_cascade(_, _, _, _))
            .WillByDefault([this](const expression&, node_id, dag_simulation& simulated, dag_write_plan& planned) {
                cascaded_changes = simulated.usage_changes;
                planned.freed = cascade_frees;
            });
    }
    std::shared_ptr<const function_definition> make_candidate(expression body) {
        return std::make_shared<const function_definition>(function_definition{
            .name = "candidate", .parameter_count = 3, .callable = {},
            .expression = std::make_shared<expression>(std::move(body))});
    }
};

}

// candidate(e, a, b) = f(b, f(e, e)): both `f`s are new and so is b, a param of the expression; the edge 2 is e, so
// the new nodes read it twice; the root 4 loses its usage. The cascade is planned from the root and what it frees is
// the plan's.
TEST_F(DagWritePlannerTest, NewNodesAreAddedAndTheCascadeIsPlannedFromTheRootOverTheUsagesTheyChange) {
    expression body{.parameter_count = 3, .roots = {5}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 2}});
    body.nodes.emplace(2, node{.content = node::param{.index = 0}});
    body.nodes.emplace(3, node{.content = node::param{.index = 0}});
    body.nodes.emplace(4, node{.content = node::call{.definition = f, .children = {2, 3}}});
    body.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {1, 4}}});
    cascade_frees = {4};
    EXPECT_CALL(plan_cascade, plan_cascade(::testing::Ref(e), 4, _, _));
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)),
              std::optional<dag_write_plan>(dag_write_plan{
                  .added = 3, .freed = {4}, .helper_nodes_added = 0, .helper_nodes_freed = 0}));
    EXPECT_EQ(cascaded_changes, (std::unordered_map<node_id, long long>{{2, 2}, {4, -1}}));
}

// candidate(e, a, b) = f(g(a), e) has the content of 4 itself, but nothing is interned: a new `f`, a new `g` and a new
// param, and the edge 2 is read once more.
TEST_F(DagWritePlannerTest, ACandidateWithTheContentOfAnExistingNodeIsStillNew) {
    expression body{.parameter_count = 3, .roots = {3}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 1}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(4, node{.content = node::param{.index = 0}});
    body.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 4}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)).value().added, 3u);
    EXPECT_EQ(cascaded_changes, (std::unordered_map<node_id, long long>{{2, 1}, {4, -1}}));
}

// candidate(e, a, b) = e is the edge 2 itself: nothing is added, and 2 takes the root's usage.
TEST_F(DagWritePlannerTest, ACandidateThatIsAnEdgeAddsNothingAndTheEdgeTakesTheRootsUsages) {
    expression body{.parameter_count = 3, .roots = {1}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)).value().added, 0u);
    EXPECT_EQ(cascaded_changes, (std::unordered_map<node_id, long long>{{2, 1}, {4, -1}}));
}

// Every usage taken is one more usage of the candidate's root, here the edge 2, and one fewer of the cut's root.
TEST_F(DagWritePlannerTest, EveryUsageTakenMovesFromTheRoot) {
    expression body{.parameter_count = 3, .roots = {1}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    sut.plan_write(traced, {dag_usage{.parent = 5, .slot = 0}, dag_usage{.parent = std::nullopt, .slot = 0}},
                   *make_candidate(body));
    EXPECT_EQ(cascaded_changes, (std::unordered_map<node_id, long long>{{2, 2}, {4, -2}}));
}

// candidate(e, a, b) = f(g(b), g(b)) with g(b) one body node read twice: one new `g`, one new `f` and one new param.
TEST_F(DagWritePlannerTest, ABodyNodeReachedTwiceIsAddedOnce) {
    expression body{.parameter_count = 3, .roots = {3}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 2}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 2}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)).value().added, 3u);
    EXPECT_EQ(cascaded_changes, (std::unordered_map<node_id, long long>{{4, -1}}));
}

// A helper h(x) = k(x) with no call yet, where k(x) = g(x) is a helper with no call either: calling h brings h's two
// nodes and, through h's call of k, k's two; a helper already called brings nothing.
TEST_F(DagWritePlannerTest, ACallOfAHelperWithNoCallBringsItsNodesAndTheHelpersItCalls) {
    std::shared_ptr<expression> k_body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {2}, .nodes = {}});
    k_body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    k_body->nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    const std::shared_ptr<const function_definition> k = std::make_shared<const function_definition>(
        function_definition{.name = "k", .parameter_count = 1, .callable = {}, .expression = k_body});
    std::shared_ptr<expression> h_body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {2}, .nodes = {}});
    h_body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    h_body->nodes.emplace(2, node{.content = node::call{.definition = k, .children = {1}}});
    const std::shared_ptr<const function_definition> h = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = h_body});
    expression body{.parameter_count = 3, .roots = {2}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    body.nodes.emplace(2, node{.content = node::call{.definition = h, .children = {1}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)).value().helper_nodes_added, 4u);
    ON_CALL(get_callers, get_callers(h_body.get())).WillByDefault(::testing::Return(1));
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)).value().helper_nodes_added, 0u);
}

// The cut of the param node 1 alone reads the first argument through 1 itself: projecting onto it changes nothing.
TEST_F(DagWritePlannerTest, ACandidateThatIsTheCutsOwnRootIsNoPlan) {
    traced.cut = cut{.expression = &e, .root = 1, .frontier = {}};
    ON_CALL(read_inputs, read_inputs(_, _))
        .WillByDefault(::testing::Return(std::vector<dag_input>{dag_input{.source = node_id{1}},
                                                                dag_input{.source = node::param{.index = 1}}}));
    expression body{.parameter_count = 2, .roots = {1}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    EXPECT_CALL(plan_cascade, plan_cascade(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.plan_write(traced, root_usages, *make_candidate(body)).has_value());
}

TEST_F(DagWritePlannerTest, ACandidateWithNoBodyIsNoPlan) {
    const function_definition primitive{.name = "p", .parameter_count = 3, .callable = {}, .expression = nullptr};
    EXPECT_EQ(sut.plan_write(traced, root_usages, primitive), std::nullopt);
}
