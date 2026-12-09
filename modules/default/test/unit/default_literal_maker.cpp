#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/default_literal_maker.hpp"

namespace {

using ::testing::_;
using ::testing::DoAll;
using ::testing::Return;
using ::testing::SaveArg;

struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockInternType {
    MOCK_METHOD(const type*, intern, (type));
};
struct MockMakePrimitive {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_primitive,
                (std::string, const type*, function_definition::callable_t), (const));
};

// The value type is int; the printer writes 37 as "37"; the pool answers the nullary type with `nullary_int`.
struct DefaultLiteralMakerTest : public ::testing::Test {
    ::testing::NiceMock<MockPrintValue> print_value;
    ::testing::NiceMock<MockInternType> intern_type;
    ::testing::NiceMock<MockMakePrimitive> make_primitive;
    default_literal_maker<::testing::NiceMock<MockPrintValue>, ::testing::NiceMock<MockInternType>,
                  ::testing::NiceMock<MockMakePrimitive>>
        sut{print_value, intern_type, make_primitive};

    type int_type{.content = std::type_index(typeid(int))};
    type nullary_int{.content = function_signature{.parameter_types = {}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "made", .function_type = nullptr, .callable = {}, .expression = nullptr});
    record owner{.output = {}, .steps = 0, .evaluations = {}};

    void SetUp() override {
        ON_CALL(print_value, print_value(_, _)).WillByDefault(Return("37"));
        ON_CALL(intern_type, intern(_)).WillByDefault(Return(&nullary_int));
        ON_CALL(make_primitive, make_primitive(_, _, _)).WillByDefault(Return(made));
    }
};

}

TEST_F(DefaultLiteralMakerTest, TheLiteralsTypeIsTheInternedNullaryFunctionReturningTheValuesType) {
    EXPECT_CALL(intern_type, intern(nullary_int)).WillOnce(Return(&nullary_int));
    EXPECT_CALL(make_primitive, make_primitive(_, &nullary_int, _)).WillOnce(Return(made));
    sut.make_literal(&int_type, std::any(37));
}

TEST_F(DefaultLiteralMakerTest, TheLiteralIsNamedByItsPrintedValue) {
    EXPECT_CALL(print_value, print_value(&int_type, _)).WillOnce(Return("37"));
    EXPECT_CALL(make_primitive, make_primitive(std::string("37"), _, _)).WillOnce(Return(made));
    sut.make_literal(&int_type, std::any(37));
}

TEST_F(DefaultLiteralMakerTest, TheValuePrintedIsTheLiteralsValue) {
    int printed = 0;
    EXPECT_CALL(print_value, print_value(_, _)).WillOnce([&printed](const type*, const std::any& value) {
        printed = std::any_cast<int>(value);
        return std::string("37");
    });
    sut.make_literal(&int_type, std::any(37));
    EXPECT_EQ(printed, 37);
}

TEST_F(DefaultLiteralMakerTest, TheLiteralsCallableReturnsTheValue) {
    function_definition::callable_t callable;
    EXPECT_CALL(make_primitive, make_primitive(_, _, _)).WillOnce(DoAll(SaveArg<2>(&callable), Return(made)));
    sut.make_literal(&int_type, std::any(37));
    size_t remaining_steps = 3;
    EXPECT_EQ(std::any_cast<int>(callable(owner, remaining_steps, nullptr)), 37);
}

TEST_F(DefaultLiteralMakerTest, TheMadePrimitiveIsReturned) {
    EXPECT_EQ(sut.make_literal(&int_type, std::any(37)), made);
}
