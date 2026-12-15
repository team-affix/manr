#include <gtest/gtest.h>
#include "infrastructure/signature_finder.hpp"
#include "value_objects/expression.hpp"

namespace {

// An expression of two parameters; the cut's root is node 3 and its frontier nodes 1 and 2.
struct SignatureFinderTest : public ::testing::Test {
    signature_finder sut;
    expression searched_expression{.parameter_count = 2, .roots = {3}, .nodes = {}};
    cut searched{.expression = &searched_expression, .root = 3, .frontier = {1, 2}};
};

}

TEST_F(SignatureFinderTest, ACutReadingNoArgumentsTakesOneBitPerEdge) {
    const cut_region region{.interior = {3}, .edges = {2, 1}, .reads_arguments = false};
    EXPECT_EQ(sut.find_signature(searched, region), (function_signature{.parameter_count = 2}));
}

TEST_F(SignatureFinderTest, ACutReadingTheArgumentsTakesTheExpressionsParametersAfterItsEdges) {
    const cut_region region{.interior = {3}, .edges = {1}, .reads_arguments = true};
    EXPECT_EQ(sut.find_signature(searched, region), (function_signature{.parameter_count = 3}));
}

TEST_F(SignatureFinderTest, ACutWithNoInputsTakesNothing) {
    const cut_region region{.interior = {3}, .edges = {}, .reads_arguments = false};
    EXPECT_EQ(sut.find_signature(searched, region), (function_signature{.parameter_count = 0}));
}

TEST_F(SignatureFinderTest, ACutReadingTheArgumentsOfAnExpressionWithoutParametersTakesOnlyItsEdges) {
    searched_expression.parameter_count = 0;
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = true};
    EXPECT_EQ(sut.find_signature(searched, region), (function_signature{.parameter_count = 2}));
}
