#include <any>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_pool.hpp"
#include "infrastructure/node_position_pool.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using evaluator_t = tracing_evaluator<function_pool, invocation_registry, node_position_pool>;

// model(x, y) = add(sq(x), sq(y)), where sq is a body, sq(a) = mul(a, a); the two calls to sq are evaluated on their
// own, and every invocation lands in the registry.
struct TracingEvaluatorIntegrationTest : public ::testing::Test {
    node_pool nodes;
    node_position_pool positions;
    function_pool bodies;
    invocation_registry main;
    invocation_registry scratch;
    evaluator_t sut{bodies, main, positions};
    evaluator_t checking{bodies, scratch, positions};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        }),
    };
    function_definition mul{
        .name = "mul",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) * std::any_cast<int>(args[1]));
        }),
    };

    const node* p0 = nodes.intern(node{.content = node::param{.index = 0}});
    const node* p1 = nodes.intern(node{.content = node::param{.index = 1}});
    const node* product = nodes.intern(node{.content = node::call{.definition = &mul, .children = {p0, p0}}});
    context_id sq_id = bodies.insert(product);
    function_definition sq{
        .name = "sq",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = sq_id,
    };
    const node* sq_x = nodes.intern(node{.content = node::call{.definition = &sq, .children = {p0}}});
    const node* sq_y = nodes.intern(node{.content = node::call{.definition = &sq, .children = {p1}}});
    const node* root = nodes.intern(node{.content = node::call{.definition = &add, .children = {sq_x, sq_y}}});
    context_id model_id = bodies.insert(root);

    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }

    static int output(const invocation& made, const std::shared_ptr<const node_position>& where) {
        return std::any_cast<int>(made.outputs.at(where));
    }
};

}

TEST_F(TracingEvaluatorIntegrationTest, TheModelGivesItsValueAtTheRoot) {
    const owned_t row = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    EXPECT_EQ(output(*row, nullptr), 9 + 16);
}

TEST_F(TracingEvaluatorIntegrationTest, EachCallToABodyIsASubcallWithItsOwnRows) {
    const owned_t row = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    ASSERT_EQ(row->subcalls.size(), 2u);
    const invocation& first = *row->subcalls.at(at({0}));
    const invocation& second = *row->subcalls.at(at({1}));
    EXPECT_EQ(std::any_cast<int>(first.arguments.at(0)), 3);
    EXPECT_EQ(std::any_cast<int>(second.arguments.at(0)), 4);
    EXPECT_EQ(output(first, at({0})), 3);
    EXPECT_EQ(output(first, at({1})), 3);
    EXPECT_EQ(output(second, nullptr), 16);
}

TEST_F(TracingEvaluatorIntegrationTest, EveryInvocationOfEveryDataRowIsInTheRegistry) {
    std::vector<owned_t> rows;
    for (const int value : {1, 2, 3})
        rows.push_back(sut.evaluate(model_id, root, {std::any(value), std::any(10 * value)}));
    EXPECT_EQ(main.get_context_invocations(model_id).size(), 3u);
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 6u);
    for (const invocation* made : main.get_context_invocations(sq_id)) {
        const int argument = std::any_cast<int>(made->arguments.at(0));
        EXPECT_EQ(output(*made, nullptr), argument * argument);
    }
}

TEST_F(TracingEvaluatorIntegrationTest, DroppingADataRowUnwindsEverythingItCalled) {
    owned_t first = sut.evaluate(model_id, root, {std::any(1), std::any(2)});
    const owned_t second = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    first.reset();
    EXPECT_EQ(main.get_context_invocations(model_id).size(), 1u);
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 2u);
}

TEST_F(TracingEvaluatorIntegrationTest, PositionsAreSharedAcrossContextsAndRows) {
    const owned_t first = sut.evaluate(model_id, root, {std::any(1), std::any(2)});
    const owned_t second = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    const std::shared_ptr<const node_position> in_model = first->outputs.find(at({0, 0}))->first;
    const std::shared_ptr<const node_position> in_sq = first->subcalls.at(at({0}))->outputs.find(at({0}))->first;
    EXPECT_EQ(in_model, at({0, 0}));
    EXPECT_EQ(in_sq, at({0}));
    EXPECT_EQ(second->outputs.find(at({0, 0}))->first, in_model);
}

TEST_F(TracingEvaluatorIntegrationTest, AnInternedCallAtTwoPositionsMakesTwoSubcalls) {
    const node* twice = nodes.intern(node{.content = node::call{.definition = &add, .children = {sq_x, sq_x}}});
    const owned_t row = sut.evaluate(model_id, twice, {std::any(5), std::any(0)});
    ASSERT_EQ(row->subcalls.size(), 2u);
    EXPECT_NE(row->subcalls.at(at({0})).get(), row->subcalls.at(at({1})).get());
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 2u);
    EXPECT_EQ(output(*row, nullptr), 50);
}

TEST_F(TracingEvaluatorIntegrationTest, ACandidateCheckedAgainstTheScratchRegistryLeavesMainUntouched) {
    const owned_t row = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    const node* candidate = nodes.intern(node{.content = node::call{.definition = &sq, .children = {p0}}});
    {
        const owned_t checked = checking.evaluate(model_id, candidate, {std::any(3)});
        EXPECT_EQ(output(*checked, nullptr), 9);
        EXPECT_EQ(main.get_context_invocations(sq_id).size(), 2u);
        EXPECT_EQ(scratch.get_context_invocations(sq_id).size(), 1u);
    }
    EXPECT_TRUE(scratch.get_context_invocations(sq_id).empty());
    EXPECT_TRUE(scratch.get_context_invocations(model_id).empty());
}

TEST_F(TracingEvaluatorIntegrationTest, AnAcceptedCandidatesSubcallIsImportedUnderItsRow) {
    const owned_t row = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    const node* candidate = nodes.intern(node{.content = node::call{.definition = &sq, .children = {p0}}});
    owned_t checked = checking.evaluate(model_id, candidate, {std::any(3)});
    owned_t result = std::move(checked->subcalls.at(nullptr));
    main.import_invocation(result);
    row->subcalls.at(at({0})) = std::move(result);
    EXPECT_TRUE(scratch.get_context_invocations(sq_id).empty());
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 2u);
    EXPECT_EQ(output(*row->subcalls.at(at({0})), nullptr), 9);
}
