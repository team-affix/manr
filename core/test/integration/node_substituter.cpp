#include <gtest/gtest.h>
#include "infrastructure/node_pool.hpp"
#include "infrastructure/node_substituter.hpp"

namespace {

struct NodeSubstituterIntegrationTest : public ::testing::Test {
    node_pool nodes;
    node_substituter<node_pool> sut{nodes};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition mul{
        .name = "mul",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };

    const node* param(size_t index) { return nodes.intern(node{.content = node::param{.index = index}}); }
    const node* call(const function_definition* definition, std::vector<const node*> children) {
        return nodes.intern(node{.content = node::call{.definition = definition, .children = children}});
    }
};

}

TEST_F(NodeSubstituterIntegrationTest, TheResultIsTheTreeBuiltDirectly) {
    const node* host_square = call(&mul, {param(0), param(0)});
    const node* candidate = call(&add, {param(0), param(1)});
    const node* result = sut.substitute(candidate, {host_square, param(1)});
    EXPECT_EQ(result, call(&add, {host_square, param(1)}));
}

TEST_F(NodeSubstituterIntegrationTest, ReplacementsAreNotSubstitutedAgain) {
    const node* candidate = call(&add, {param(0), param(1)});
    const node* result = sut.substitute(candidate, {param(1), param(0)});
    EXPECT_EQ(result, call(&add, {param(1), param(0)}));
}

TEST_F(NodeSubstituterIntegrationTest, AnIdentitySubstitutionReturnsTheSameNode) {
    const node* candidate = call(&add, {call(&mul, {param(0), param(1)}), param(0)});
    EXPECT_EQ(sut.substitute(candidate, {param(0), param(1)}), candidate);
}

TEST_F(NodeSubstituterIntegrationTest, AnUnusedReplacementIsSimplyDropped) {
    const node* candidate = call(&mul, {param(1), param(1)});
    EXPECT_EQ(sut.substitute(candidate, {param(7), param(8)}), call(&mul, {param(8), param(8)}));
}
