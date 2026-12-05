#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/node_position_pool.hpp"
#include "infrastructure/cut_input_finder.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_locator.hpp"
#include "infrastructure/node_pool.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_substituter.hpp"

namespace {

// Replacing a cut with real interning: which syntax the body holds afterwards.
struct CutReplacerIntegrationTest : public ::testing::Test {
    node_position_pool positions;
    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }
    node_pool nodes;
    function_pool bodies;
    node_locator locator;
    cut_input_finder<function_pool, node_locator, node_position_pool> finder{bodies, locator, positions};
    node_substituter<node_pool> substituter{nodes};
    node_replacer<node_pool> replacer{nodes};
    cut_replacer<function_pool, cut_input_finder<function_pool, node_locator, node_position_pool>, node_locator,
                 node_pool, node_substituter<node_pool>, node_replacer<node_pool>, function_pool> sut{
        bodies, finder, locator, nodes, substituter, replacer, bodies};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition sub{
        .name = "sub",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition mul{
        .name = "mul",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };

    const node* p0 = param(0);
    const node* p1 = param(1);
    context_id model_id = bodies.insert(p0);
    function_definition model{
        .name = "model",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = model_id,
    };

    const node* param(size_t index) { return nodes.intern(node{.content = node::param{.index = index}}); }
    const node* call(const function_definition* definition, std::vector<const node*> children) {
        return nodes.intern(node{.content = node::call{.definition = definition, .children = children}});
    }
};

}

TEST_F(CutReplacerIntegrationTest, ReplacingTheWholeBodyMakesTheCandidateItsRoot) {
    bodies.set(model_id, call(&sub, {call(&add, {p0, p1}), p1}));
    sut.replace_cut(cut{.body = &model, .root = at({}), .frontier = {}}, p0);
    EXPECT_EQ(bodies.get(model_id), p0);
}

TEST_F(CutReplacerIntegrationTest, ADroppedInputsSubtreeLeavesTheBody) {
    const node* zero = call(&mul, {p1, call(&sub, {p0, p0})});
    bodies.set(model_id, call(&add, {p0, zero}));
    sut.replace_cut(cut{.body = &model, .root = at({}), .frontier = {at({0}), at({1})}}, param(0));
    EXPECT_EQ(bodies.get(model_id), p0);
}

TEST_F(CutReplacerIntegrationTest, AConstantCanStartReadingAParamNothingReadBefore) {
    bodies.set(model_id, call(&add, {call(&four, {}), p1}));
    sut.replace_cut(cut{.body = &model, .root = at({0}), .frontier = {}}, call(&mul, {param(0), param(0)}));
    EXPECT_EQ(bodies.get(model_id), call(&add, {call(&mul, {p0, p0}), p1}));
}

TEST_F(CutReplacerIntegrationTest, AMixedCutWiresEdgesFirstThenArguments) {
    const node* product = call(&mul, {p0, p1});
    bodies.set(model_id, call(&add, {product, p1}));
    sut.replace_cut(cut{.body = &model, .root = at({}), .frontier = {at({0})}},
                    call(&add, {param(2), param(0)}));
    EXPECT_EQ(bodies.get(model_id), call(&add, {p1, product}));
}

TEST_F(CutReplacerIntegrationTest, OneOccurrenceOfASharedNodeIsReplacedAlone) {
    bodies.set(model_id, call(&add, {call(&mul, {p0, p0}), call(&four, {})}));
    sut.replace_cut(cut{.body = &model, .root = at({0, 0}), .frontier = {}}, param(1));
    EXPECT_EQ(bodies.get(model_id), call(&add, {call(&mul, {p1, p0}), call(&four, {})}));
}

TEST_F(CutReplacerIntegrationTest, ACutCanSeverOneOccurrenceAndKeepTheOther) {
    const node* root = call(&add, {call(&mul, {p0, p0}), p1});
    bodies.set(model_id, root);
    sut.replace_cut(cut{.body = &model, .root = at({0}), .frontier = {at({0, 1})}},
                    call(&mul, {param(0), param(1)}));
    EXPECT_EQ(bodies.get(model_id), root);
}

TEST_F(CutReplacerIntegrationTest, ReplacingACutInACalledBodyLeavesTheCallerAsItIs) {
    const context_id helper_id = bodies.insert(call(&add, {p0, p0}));
    const function_definition helper{
        .name = "helper",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = helper_id,
    };
    const node* root = call(&add, {call(&helper, {p0}), p1});
    bodies.set(model_id, root);
    const node* square = call(&mul, {param(0), param(0)});
    sut.replace_cut(cut{.body = &helper, .root = at({}), .frontier = {}}, square);
    EXPECT_EQ(bodies.get(helper_id), square);
    EXPECT_EQ(bodies.get(model_id), root);
}
