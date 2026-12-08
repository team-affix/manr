#include <any>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/equality_table.hpp"

namespace {

struct EqualityTableTest : public ::testing::Test {
    equality_table sut;

    type_equality int_equality{.equals = [](const std::any& left, const std::any& right) {
        return std::any_cast<int>(left) == std::any_cast<int>(right);
    }};
    type_equality string_equality{.equals = [](const std::any& left, const std::any& right) {
        return std::any_cast<std::string>(left) == std::any_cast<std::string>(right);
    }};
};

}

TEST_F(EqualityTableTest, AnInsertedEqualityIsFoundByItsType) {
    sut.insert(std::type_index(typeid(int)), int_equality);
    const type_equality& found = sut.get(std::type_index(typeid(int)));
    EXPECT_TRUE(found.equals(std::any(3), std::any(3)));
    EXPECT_FALSE(found.equals(std::any(3), std::any(4)));
}

TEST_F(EqualityTableTest, EachTypeFindsItsOwnEquality) {
    sut.insert(std::type_index(typeid(int)), int_equality);
    sut.insert(std::type_index(typeid(std::string)), string_equality);
    EXPECT_TRUE(sut.get(std::type_index(typeid(std::string))).equals(std::any(std::string("a")),
                                                                       std::any(std::string("a"))));
    EXPECT_TRUE(sut.get(std::type_index(typeid(int))).equals(std::any(1), std::any(1)));
}

TEST_F(EqualityTableTest, GettingTheSameTypeTwiceFindsTheSameEquality) {
    sut.insert(std::type_index(typeid(int)), int_equality);
    EXPECT_EQ(&sut.get(std::type_index(typeid(int))), &sut.get(std::type_index(typeid(int))));
}

TEST_F(EqualityTableTest, ATypeNeverInsertedIsNotFound) {
    sut.insert(std::type_index(typeid(int)), int_equality);
    EXPECT_THROW(sut.get(std::type_index(typeid(std::string))), std::out_of_range);
}

TEST_F(EqualityTableTest, InsertingATypeTwiceThrowsInDebug) {
    sut.insert(std::type_index(typeid(int)), int_equality);
    EXPECT_THROW(sut.insert(std::type_index(typeid(int)), string_equality), std::logic_error);
}

TEST_F(EqualityTableTest, ARefusedSecondInsertKeepsTheFirstEquality) {
    sut.insert(std::type_index(typeid(int)), int_equality);
    EXPECT_THROW(sut.insert(std::type_index(typeid(int)), string_equality), std::logic_error);
    EXPECT_TRUE(sut.get(std::type_index(typeid(int))).equals(std::any(2), std::any(2)));
}
