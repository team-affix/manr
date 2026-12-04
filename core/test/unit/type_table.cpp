#include <any>
#include <functional>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/type_table.hpp"

namespace {

struct TypeTableTest : public ::testing::Test {
    type_table table;
    type int_type{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<int>(left) == std::any_cast<int>(right);
        },
        .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value)); },
    };
    type string_type{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<std::string>(left) == std::any_cast<std::string>(right);
        },
        .hash = [](const std::any& value) { return std::hash<std::string>{}(std::any_cast<std::string>(value)); },
    };
};

}

TEST_F(TypeTableTest, GetReturnsTheDescriptorInsertedUnderTheType) {
    table.insert(typeid(int), int_type);
    const type& found = table.get(typeid(int));
    EXPECT_TRUE(found.equals(std::any(5), std::any(5)));
    EXPECT_FALSE(found.equals(std::any(5), std::any(6)));
    EXPECT_EQ(found.hash(std::any(5)), std::hash<int>{}(5));
}

TEST_F(TypeTableTest, EachTypeGetsItsOwnDescriptor) {
    table.insert(typeid(int), int_type);
    table.insert(typeid(std::string), string_type);
    EXPECT_TRUE(table.get(typeid(std::string)).equals(std::any(std::string("a")), std::any(std::string("a"))));
    EXPECT_TRUE(table.get(typeid(int)).equals(std::any(1), std::any(1)));
}

TEST_F(TypeTableTest, TheKeyOfAValueIsItsOwnCppType) {
    table.insert(typeid(int), int_type);
    const std::any five = 5;
    EXPECT_TRUE(table.get(five.type()).equals(five, std::any(5)));
}

TEST_F(TypeTableTest, GetThrowsForATypeNeverInserted) {
    EXPECT_THROW(table.get(typeid(int)), std::out_of_range);
}

TEST_F(TypeTableTest, InsertingATypeTwiceThrowsInDebug) {
    table.insert(typeid(int), int_type);
    EXPECT_THROW(table.insert(typeid(int), int_type), std::logic_error);
}
