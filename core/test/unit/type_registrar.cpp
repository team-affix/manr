#include <any>
#include <string>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/type_registrar.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockInternType {
    MOCK_METHOD(const type*, intern, (type));
};
struct MockInsertEquality {
    MOCK_METHOD(void, insert, (std::type_index, type_equality));
};
struct MockInsertFormat {
    MOCK_METHOD(void, insert, (std::type_index, type_format));
};

struct TypeRegistrarTest : public ::testing::Test {
    NiceMock<MockInternType> intern_type;
    NiceMock<MockInsertEquality> insert_equality;
    NiceMock<MockInsertFormat> insert_format;
    type_registrar<NiceMock<MockInternType>, NiceMock<MockInsertEquality>, NiceMock<MockInsertFormat>> sut{
        intern_type, insert_equality, insert_format};

    type int_type{.content = std::type_index(typeid(int))};
    type_equality int_equality{.equals = [](const std::any& left, const std::any& right) {
        return std::any_cast<int>(left) == std::any_cast<int>(right);
    }};
    type_format int_format{.print = [](const std::any& value) { return std::to_string(std::any_cast<int>(value)); }};

    void SetUp() override {
        ON_CALL(intern_type, intern(_)).WillByDefault(Return(&int_type));
    }
};

}

TEST_F(TypeRegistrarTest, TheBaseTypeOfTheKeyIsInternedAndReturned) {
    EXPECT_CALL(intern_type, intern(type{.content = std::type_index(typeid(int))})).WillOnce(Return(&int_type));
    EXPECT_EQ(sut.register_type(std::type_index(typeid(int)), int_equality, int_format), &int_type);
}

TEST_F(TypeRegistrarTest, TheEqualityIsStoredUnderTheKey) {
    EXPECT_CALL(insert_equality, insert(std::type_index(typeid(int)), _))
        .WillOnce([](std::type_index, type_equality stored) {
            EXPECT_TRUE(stored.equals(std::any(4), std::any(4)));
            EXPECT_FALSE(stored.equals(std::any(4), std::any(5)));
        });
    sut.register_type(std::type_index(typeid(int)), int_equality, int_format);
}

TEST_F(TypeRegistrarTest, TheFormatIsStoredUnderTheKey) {
    EXPECT_CALL(insert_format, insert(std::type_index(typeid(int)), _))
        .WillOnce([](std::type_index, type_format stored) { EXPECT_EQ(stored.print(std::any(12)), "12"); });
    sut.register_type(std::type_index(typeid(int)), int_equality, int_format);
}
