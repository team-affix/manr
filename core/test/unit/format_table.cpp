#include <any>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/format_table.hpp"

namespace {

struct FormatTableTest : public ::testing::Test {
    format_table sut;

    type_format int_format{.print = [](const std::any& value) { return std::to_string(std::any_cast<int>(value)); }};
    type_format string_format{.print = [](const std::any& value) { return std::any_cast<std::string>(value); }};
};

}

TEST_F(FormatTableTest, AnInsertedFormatIsFoundByItsType) {
    sut.insert(std::type_index(typeid(int)), int_format);
    EXPECT_EQ(sut.get(std::type_index(typeid(int))).print(std::any(42)), "42");
}

TEST_F(FormatTableTest, EachTypeFindsItsOwnFormat) {
    sut.insert(std::type_index(typeid(int)), int_format);
    sut.insert(std::type_index(typeid(std::string)), string_format);
    EXPECT_EQ(sut.get(std::type_index(typeid(std::string))).print(std::any(std::string("a"))), "a");
    EXPECT_EQ(sut.get(std::type_index(typeid(int))).print(std::any(7)), "7");
}

TEST_F(FormatTableTest, GettingTheSameTypeTwiceFindsTheSameFormat) {
    sut.insert(std::type_index(typeid(int)), int_format);
    EXPECT_EQ(&sut.get(std::type_index(typeid(int))), &sut.get(std::type_index(typeid(int))));
}

TEST_F(FormatTableTest, ATypeNeverInsertedIsNotFound) {
    sut.insert(std::type_index(typeid(int)), int_format);
    EXPECT_THROW(sut.get(std::type_index(typeid(std::string))), std::out_of_range);
}

TEST_F(FormatTableTest, InsertingATypeTwiceThrowsInDebug) {
    sut.insert(std::type_index(typeid(int)), int_format);
    EXPECT_THROW(sut.insert(std::type_index(typeid(int)), string_format), std::logic_error);
}

TEST_F(FormatTableTest, ARefusedSecondInsertKeepsTheFirstFormat) {
    sut.insert(std::type_index(typeid(int)), int_format);
    EXPECT_THROW(sut.insert(std::type_index(typeid(int)), string_format), std::logic_error);
    EXPECT_EQ(sut.get(std::type_index(typeid(int))).print(std::any(3)), "3");
}
