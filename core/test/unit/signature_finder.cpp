#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/signature_finder.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindType {
    MOCK_METHOD(const type*, find_type, (const expression&, node_id), (const));
};

// An expression of two parameters; the type finder gives node 3 (the cut's root) `result_type`, and nodes 1 and 2
// (its edges) `first_edge_type` and `second_edge_type`.
struct SignatureFinderTest : public ::testing::Test {
    NiceMock<MockFindType> find_type;
    signature_finder<NiceMock<MockFindType>> sut{find_type};
    type result_type{.content = std::type_index(typeid(int))};
    type first_edge_type{.content = std::type_index(typeid(long))};
    type second_edge_type{.content = std::type_index(typeid(char))};
    type first_parameter_type{.content = std::type_index(typeid(short))};
    type second_parameter_type{.content = std::type_index(typeid(bool))};
    expression searched_expression{
        .parameter_types = {&first_parameter_type, &second_parameter_type}, .root = 3, .nodes = {}};
    cut searched{.expression = &searched_expression, .root = 3, .frontier = {1, 2}};

    void SetUp() override {
        ON_CALL(find_type, find_type(Ref(searched_expression), 3)).WillByDefault(Return(&result_type));
        ON_CALL(find_type, find_type(Ref(searched_expression), 1)).WillByDefault(Return(&first_edge_type));
        ON_CALL(find_type, find_type(Ref(searched_expression), 2)).WillByDefault(Return(&second_edge_type));
    }
};

}

TEST_F(SignatureFinderTest, ACutReadingNoArgumentsTakesItsEdgesInOrderAndReturnsItsRootsType) {
    const cut_region region{.interior = {3}, .edges = {2, 1}, .reads_arguments = false};
    EXPECT_EQ(sut.find_signature(searched, region),
              (function_signature{.parameter_types = {&second_edge_type, &first_edge_type},
                                  .return_type = &result_type}));
}

TEST_F(SignatureFinderTest, ACutReadingTheArgumentsTakesTheExpressionsParametersAfterItsEdges) {
    const cut_region region{.interior = {3}, .edges = {1}, .reads_arguments = true};
    EXPECT_EQ(sut.find_signature(searched, region),
              (function_signature{.parameter_types = {&first_edge_type, &first_parameter_type,
                                                      &second_parameter_type},
                                  .return_type = &result_type}));
}

TEST_F(SignatureFinderTest, ACutWithNoInputsTakesNothing) {
    const cut_region region{.interior = {3}, .edges = {}, .reads_arguments = false};
    EXPECT_EQ(sut.find_signature(searched, region),
              (function_signature{.parameter_types = {}, .return_type = &result_type}));
}

TEST_F(SignatureFinderTest, ACutReadingTheArgumentsOfAnExpressionWithoutParametersTakesOnlyItsEdges) {
    searched_expression.parameter_types.clear();
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = true};
    EXPECT_EQ(sut.find_signature(searched, region),
              (function_signature{.parameter_types = {&first_edge_type, &second_edge_type},
                                  .return_type = &result_type}));
}

TEST_F(SignatureFinderTest, TheTypesAreFoundInTheCutsExpression) {
    const cut_region region{.interior = {3}, .edges = {1}, .reads_arguments = false};
    EXPECT_CALL(find_type, find_type(Ref(searched_expression), 3)).WillOnce(Return(&result_type));
    EXPECT_CALL(find_type, find_type(Ref(searched_expression), 1)).WillOnce(Return(&first_edge_type));
    sut.find_signature(searched, region);
}
