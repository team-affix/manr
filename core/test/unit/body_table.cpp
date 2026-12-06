#include <stdexcept>
#include <gtest/gtest.h>
#include "infrastructure/body_table.hpp"

namespace {

struct BodyTableTest : public ::testing::Test {
    body_table sut;
    function_definition first{.name = "first", .function_type = nullptr, .callable = {}};
    function_definition second{.name = "second", .function_type = nullptr, .callable = {}};
    body first_body{{}};
    body second_body{{}};
};

}

TEST_F(BodyTableTest, GetReturnsTheBodyInsertedUnderTheDefinition) {
    sut.insert(&first, &first_body);
    sut.insert(&second, &second_body);
    EXPECT_EQ(sut.get(&first), &first_body);
    EXPECT_EQ(sut.get(&second), &second_body);
}

TEST_F(BodyTableTest, ADefinitionNeverInsertedHasNoBody) {
    EXPECT_EQ(sut.get(&first), nullptr);
}

TEST_F(BodyTableTest, AnErasedDefinitionHasNoBody) {
    sut.insert(&first, &first_body);
    sut.erase(&first);
    EXPECT_EQ(sut.get(&first), nullptr);
}

TEST_F(BodyTableTest, InsertingADefinitionTwiceThrowsInDebug) {
    sut.insert(&first, &first_body);
    EXPECT_THROW(sut.insert(&first, &second_body), std::logic_error);
}
