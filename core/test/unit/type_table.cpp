#include <any>
#include <functional>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/type_table.hpp"

namespace {

struct TypeTableTest : public ::testing::Test {
    type_table sut;
    type_descriptor int_descriptor{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<int>(left) == std::any_cast<int>(right);
        },
        .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value)); },
    };
    type_descriptor string_descriptor{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<std::string>(left) == std::any_cast<std::string>(right);
        },
        .hash = [](const std::any& value) { return std::hash<std::string>{}(std::any_cast<std::string>(value)); },
    };
};

}

TEST_F(TypeTableTest, GetReturnsTheDescriptorInsertedUnderTheType) {
    sut.insert(typeid(int), int_descriptor);
    const type_descriptor& found = sut.get(typeid(int));
    EXPECT_TRUE(found.equals(std::any(5), std::any(5)));
    EXPECT_FALSE(found.equals(std::any(5), std::any(6)));
    EXPECT_EQ(found.hash(std::any(5)), std::hash<int>{}(5));
}

TEST_F(TypeTableTest, EachTypeGetsItsOwnDescriptor) {
    sut.insert(typeid(int), int_descriptor);
    sut.insert(typeid(std::string), string_descriptor);
    EXPECT_TRUE(sut.get(typeid(std::string)).equals(std::any(std::string("a")), std::any(std::string("a"))));
    EXPECT_TRUE(sut.get(typeid(int)).equals(std::any(1), std::any(1)));
}

TEST_F(TypeTableTest, GetThrowsForATypeNeverInserted) {
    EXPECT_THROW(sut.get(typeid(int)), std::out_of_range);
}

TEST_F(TypeTableTest, InsertingATypeTwiceThrowsInDebug) {
    sut.insert(typeid(int), int_descriptor);
    EXPECT_THROW(sut.insert(typeid(int), int_descriptor), std::logic_error);
}
