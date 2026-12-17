#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_write_planner.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockReadInputs {
    MOCK_METHOD(std::vector<node>, read_inputs, (const expression&, const cut_region&), (const));
};
struct MockFindNode {
    MOCK_METHOD(std::optional<node_id>, find_node, (const expression*, const node&), (const));
};
struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};

// Shared syntax over 1 = p0 and 2 = p1: 3 = g(1), 4 = f(3, 2) and 5 = f(4, 3), the one root; 3 is read by 4 and 5.
// The cut is rooted at 4, with 2 its one edge and its interior 4 and 3 reading the arguments: its inputs are 2, then
// p0 and p1. The store holds what the expression holds.
struct DagWritePlannerTest : public ::testing::Test {
    NiceMock<MockReadInputs> read_inputs;
    NiceMock<MockFindNode> find_node;
    NiceMock<MockGetUsages> get_usages;
    dag_write_planner<NiceMock<MockReadInputs>, NiceMock<MockFindNode>, NiceMock<MockGetUsages>> sut{
        read_inputs, find_node, get_usages};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression e{.parameter_count = 2, .roots = {5}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages;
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
        usages[1] = {dag_usage{.parent = 3, .slot = 0}};
        usages[2] = {dag_usage{.parent = 4, .slot = 1}};
        usages[3] = {dag_usage{.parent = 4, .slot = 0}, dag_usage{.parent = 5, .slot = 1}};
        usages[4] = {dag_usage{.parent = 5, .slot = 0}};
        usages[5] = {dag_usage{.parent = std::nullopt, .slot = 0}};
        ON_CALL(read_inputs, read_inputs(_, _)).WillByDefault([this](const expression&, const cut_region&) {
            return std::vector<node>{e.nodes.at(2), node{.content = node::param{.index = 0}},
                                     node{.content = node::param{.index = 1}}};
        });
        ON_CALL(find_node, find_node(_, _)).WillByDefault([this](const expression*, const node& content) {
            for (const auto& [id, held] : e.nodes)
                if (held == content) return std::optional<node_id>(id);
            return std::optional<node_id>();
        });
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
    }
    std::shared_ptr<const function_definition> make_candidate(expression body) {
        return std::make_shared<const function_definition>(function_definition{
            .name = "candidate", .parameter_count = 3, .callable = {},
            .expression = std::make_shared<expression>(std::move(body))});
    }
};

}

// candidate(e, a, b) = f(b, f(e, e)): its first `f` is new, the param b is the edge 2 itself, so nothing is reused.
// The root 4 goes; 3 stays, still read by 5; the new nodes read 2 three times, so it stays.
TEST_F(DagWritePlannerTest, NewNodesAreAddedAndWhatOnlyTheCutUsedIsFreed) {
    expression body{.parameter_count = 3, .roots = {5}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 2}});
    body.nodes.emplace(2, node{.content = node::param{.index = 0}});
    body.nodes.emplace(3, node{.content = node::param{.index = 0}});
    body.nodes.emplace(4, node{.content = node::call{.definition = f, .children = {2, 3}}});
    body.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {1, 4}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)),
              std::optional<dag_write_plan>(dag_write_plan{.added = 2, .freed = {4}, .reused = {}}));
}

// candidate(e, a, b) = f(g(a), e) is 4 itself: no plan.
TEST_F(DagWritePlannerTest, ACandidateThatIsTheCutsRootIsNoPlan) {
    expression body{.parameter_count = 3, .roots = {3}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 1}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(4, node{.content = node::param{.index = 0}});
    body.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 4}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)), std::nullopt);
}

// candidate(e, a, b) = g(a) is the existing 3: reused, and it now has the root's usage, so it stays; 4 is freed, and
// with it the edge 2, which only 4 read and the candidate does not.
TEST_F(DagWritePlannerTest, ACandidateThatIsAnExistingNodeReusesItAndAddsNothing) {
    expression body{.parameter_count = 3, .roots = {2}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 1}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)),
              std::optional<dag_write_plan>(dag_write_plan{.added = 0, .freed = {4, 2}, .reused = {3}}));
}

// candidate(e, a, b) = f(g(b), g(b)) with g(b) twice: one new `g` and one new `f`.
TEST_F(DagWritePlannerTest, EqualNewNodesAreAddedOnce) {
    expression body{.parameter_count = 3, .roots = {5}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 2}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(3, node{.content = node::param{.index = 2}});
    body.nodes.emplace(4, node{.content = node::call{.definition = g, .children = {3}}});
    body.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {2, 4}}});
    EXPECT_EQ(sut.plan_write(traced, root_usages, *make_candidate(body)).value().added, 2u);
}

// With 5's own usage moved, the root 5 goes, and with it 4 and then 3, but not the params, which the new node reads.
TEST_F(DagWritePlannerTest, FreeingCascadesDownThroughEveryNodeLeftUnused) {
    traced.cut.root = 5;
    traced.cut.frontier = {};
    expression body{.parameter_count = 3, .roots = {3}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 1}});
    body.nodes.emplace(2, node{.content = node::param{.index = 2}});
    body.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {1, 2}}});
    const std::optional<dag_write_plan> planned =
        sut.plan_write(traced, {dag_usage{.parent = std::nullopt, .slot = 0}}, *make_candidate(body));
    ASSERT_TRUE(planned.has_value());
    EXPECT_EQ(planned.value().added, 1u);
    EXPECT_EQ(std::set<node_id>(planned.value().freed.begin(), planned.value().freed.end()),
              (std::set<node_id>{5, 4, 3}));
}

TEST_F(DagWritePlannerTest, ACandidateWithNoBodyIsNoPlan) {
    const function_definition primitive{.name = "p", .parameter_count = 3, .callable = {}, .expression = nullptr};
    EXPECT_EQ(sut.plan_write(traced, root_usages, primitive), std::nullopt);
}
