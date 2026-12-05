#include <algorithm>
#include <any>
#include <memory>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/function_pool.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_pool.hpp"
#include "infrastructure/node_position_pool.hpp"
#include "infrastructure/tracing_evaluator.hpp"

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

    function_definition checked_halve{
        .name = "checked_halve",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            const int value = std::any_cast<int>(args[0]);
            if (value % 2 != 0) throw std::invalid_argument("odd");
            return std::any(value / 2);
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

TEST_F(TracingEvaluatorIntegrationTest, OutputsMatchDirectComputationOnManyRows) {
    for (int first = -5; first <= 5; ++first) {
        for (int second = -5; second <= 5; ++second) {
            const owned_t row = sut.evaluate(model_id, root, {std::any(first), std::any(second)});
            EXPECT_EQ(output(*row, nullptr), first * first + second * second);
            EXPECT_EQ(output(*row, at({0})), first * first);
            EXPECT_EQ(output(*row, at({1})), second * second);
        }
    }
    EXPECT_TRUE(main.get_context_invocations(model_id).empty());
    EXPECT_TRUE(main.get_context_invocations(sq_id).empty());
}

TEST_F(TracingEvaluatorIntegrationTest, EqualArgumentsMakeSeparateInvocations) {
    const owned_t first = sut.evaluate(model_id, root, {std::any(2), std::any(2)});
    const owned_t second = sut.evaluate(model_id, root, {std::any(2), std::any(2)});
    EXPECT_EQ(main.get_context_invocations(model_id).size(), 2u);
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 4u);
}

TEST_F(TracingEvaluatorIntegrationTest, ABodyCalledFromTwoContextsGathersRowsFromBoth) {
    const node* via_sq = nodes.intern(node{.content = node::call{.definition = &sq, .children = {p0}}});
    const context_id wrapper_id = bodies.insert(via_sq);
    const function_definition wrapper{
        .name = "wrapper",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = wrapper_id,
    };
    const node* top = nodes.intern(node{.content = node::call{.definition = &add, .children = {
        sq_x,
        nodes.intern(node{.content = node::call{.definition = &wrapper, .children = {p1}}}),
    }}});
    const owned_t row = sut.evaluate(model_id, top, {std::any(3), std::any(4)});
    EXPECT_EQ(output(*row, nullptr), 25);
    EXPECT_EQ(main.get_context_invocations(wrapper_id).size(), 1u);
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 2u);
    std::vector<int> arguments;
    for (const invocation* made : main.get_context_invocations(sq_id))
        arguments.push_back(std::any_cast<int>(made->arguments.at(0)));
    std::sort(arguments.begin(), arguments.end());
    EXPECT_EQ(arguments, (std::vector<int>{3, 4}));
}

TEST_F(TracingEvaluatorIntegrationTest, AChainOfBodiesEachCallingTheNextIsTracedToTheBottom) {
    std::vector<context_id> chain;
    std::vector<std::unique_ptr<function_definition>> definitions;
    const node* below = product;
    context_id below_id = sq_id;
    for (int depth = 0; depth < 100; ++depth) {
        definitions.push_back(std::make_unique<function_definition>(function_definition{
            .name = "level",
            .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
            .implementation = below_id,
        }));
        below = nodes.intern(node{.content = node::call{.definition = definitions.back().get(), .children = {p0}}});
        below_id = bodies.insert(below);
        chain.push_back(below_id);
    }
    const owned_t top = sut.evaluate(below_id, below, {std::any(6)});
    EXPECT_EQ(output(*top, nullptr), 36);
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 1u);
    for (const context_id level : chain)
        EXPECT_EQ(main.get_context_invocations(level).size(), 1u);
    const invocation* walk = top.get();
    size_t depth = 0;
    while (!walk->subcalls.empty()) {
        walk = walk->subcalls.at(nullptr).get();
        ++depth;
    }
    EXPECT_EQ(depth, 100u);
    EXPECT_EQ(walk->context, sq_id);
}

TEST_F(TracingEvaluatorIntegrationTest, RewritingABodyInThePoolChangesTheNextTrace) {
    const owned_t before = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    EXPECT_EQ(output(*before, nullptr), 25);
    bodies.set(sq_id, nodes.intern(node{.content = node::call{.definition = &add, .children = {p0, p0}}}));
    const owned_t after = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    EXPECT_EQ(output(*after, nullptr), 14);
    EXPECT_EQ(output(*before, nullptr), 25);
}

TEST_F(TracingEvaluatorIntegrationTest, AFailureDeepInATraceLeavesTheRegistryClean) {
    const node* halved = nodes.intern(node{.content = node::call{.definition = &checked_halve, .children = {p0}}});
    const context_id halve_id = bodies.insert(halved);
    const function_definition halve{
        .name = "halve",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = halve_id,
    };
    const node* top = nodes.intern(node{.content = node::call{.definition = &add, .children = {
        sq_x,
        nodes.intern(node{.content = node::call{.definition = &halve, .children = {p1}}}),
    }}});
    EXPECT_THROW(sut.evaluate(model_id, top, {std::any(3), std::any(5)}), std::invalid_argument);
    EXPECT_TRUE(main.get_context_invocations(model_id).empty());
    EXPECT_TRUE(main.get_context_invocations(sq_id).empty());
    EXPECT_TRUE(main.get_context_invocations(halve_id).empty());
    const owned_t fine = sut.evaluate(model_id, top, {std::any(3), std::any(6)});
    EXPECT_EQ(output(*fine, nullptr), 12);
}

TEST_F(TracingEvaluatorIntegrationTest, ARejectedCandidateLeavesBothRegistriesAsTheyWere) {
    const owned_t row = sut.evaluate(model_id, root, {std::any(3), std::any(4)});
    const node* candidate = nodes.intern(node{.content = node::call{.definition = &add, .children = {sq_x, sq_x}}});
    {
        const owned_t checked = checking.evaluate(model_id, candidate, {std::any(3), std::any(4)});
        EXPECT_NE(output(*checked, nullptr), output(*row, nullptr));
        EXPECT_EQ(scratch.get_context_invocations(sq_id).size(), 2u);
    }
    EXPECT_TRUE(scratch.get_context_invocations(sq_id).empty());
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 2u);
    EXPECT_EQ(main.get_context_invocations(model_id).size(), 1u);
}

TEST_F(TracingEvaluatorIntegrationTest, AnAcceptedCandidatePerRowIsImportedUnderEachRow) {
    std::vector<owned_t> rows;
    for (const int value : {1, 2, 3})
        rows.push_back(sut.evaluate(model_id, root, {std::any(value), std::any(value)}));
    const node* candidate = nodes.intern(node{.content = node::call{.definition = &sq, .children = {p0}}});
    for (owned_t& row : rows) {
        owned_t checked = checking.evaluate(model_id, candidate, row->arguments);
        owned_t result = std::move(checked->subcalls.at(nullptr));
        main.import_invocation(result);
        row->subcalls.at(at({1})) = std::move(result);
    }
    EXPECT_TRUE(scratch.get_context_invocations(sq_id).empty());
    EXPECT_EQ(main.get_context_invocations(sq_id).size(), 6u);
    for (const owned_t& row : rows) {
        const int value = std::any_cast<int>(row->arguments.at(0));
        EXPECT_EQ(output(*row->subcalls.at(at({1})), nullptr), value * value);
    }
    rows.clear();
    EXPECT_TRUE(main.get_context_invocations(sq_id).empty());
}
