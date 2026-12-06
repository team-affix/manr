#include <string>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_signature_finder.hpp"

namespace {

using ::testing::Ref;
using ::testing::Return;

struct MockFindType {
    MOCK_METHOD(const type*, find_type, (const body&, node_id), (const));
};

struct CutSignatureFinderTest : public ::testing::Test {
    MockFindType find_type;
    cut_signature_finder<MockFindType> sut{find_type};
    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type string_type{.content = std::type_index(typeid(std::string))};
    body syntax{{&int_type, &string_type}};
    cut found{.body = &syntax, .root = 9, .frontier = {4, 5}};

    void SetUp() override {
        EXPECT_CALL(find_type, find_type(Ref(syntax), 9)).WillRepeatedly(Return(&bool_type));
        EXPECT_CALL(find_type, find_type(Ref(syntax), 4)).WillRepeatedly(Return(&string_type));
        EXPECT_CALL(find_type, find_type(Ref(syntax), 5)).WillRepeatedly(Return(&int_type));
    }
};

}

TEST_F(CutSignatureFinderTest, ItTakesTheEdgesInOrderAndReturnsWhatTheRootGives) {
    const cut_region region{.interior = {9}, .edges = {4, 5}, .reads_arguments = false};
    EXPECT_EQ(sut.find_signature(found, region),
              (function_signature{.parameter_types = {&string_type, &int_type}, .return_type = &bool_type}));
}

TEST_F(CutSignatureFinderTest, ACutThatReadsArgumentsTakesTheBodysParametersAfterTheEdges) {
    const cut_region region{.interior = {9}, .edges = {4, 5}, .reads_arguments = true};
    EXPECT_EQ(sut.find_signature(found, region),
              (function_signature{.parameter_types = {&string_type, &int_type, &int_type, &string_type},
                                  .return_type = &bool_type}));
}

TEST_F(CutSignatureFinderTest, ACutWithNoInputsTakesNothing) {
    const cut_region region{.interior = {9}, .edges = {}, .reads_arguments = false};
    EXPECT_EQ(sut.find_signature(found, region),
              (function_signature{.parameter_types = {}, .return_type = &bool_type}));
}
