#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/default_case_maker.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::DoAll;
using ::testing::Field;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::SaveArg;

struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};
struct MockInternType {
    MOCK_METHOD(const type*, intern, (type));
};
struct MockMakePrimitive {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_primitive,
                (std::string, const type*, function_definition::callable_t), (const));
};

// Keys are ints; arms take (string, bool) and return a string. The pool answers the arm type with `arm_type` and
// the case's type with `case_type`.
struct DefaultCaseMakerTest : public ::testing::Test {
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockApplyFunction> apply_function;
    NiceMock<MockInternType> intern_type;
    NiceMock<MockMakePrimitive> make_primitive;
    default_case_maker<NiceMock<MockCompareValues>, NiceMock<MockApplyFunction>, NiceMock<MockInternType>,
               NiceMock<MockMakePrimitive>>
        sut{compare_values, apply_function, intern_type, make_primitive};

    type key_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
    type bool_type{.content = std::type_index(typeid(bool))};
    function_signature arm_signature{.parameter_types = {&string_type, &bool_type}, .return_type = &string_type};
    type arm_type{.content = arm_signature};
    type case_type{.content = function_signature{.parameter_types = {}, .return_type = &string_type}};
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "made", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> default_arm = std::make_shared<const function_definition>(
        function_definition{.name = "default", .function_type = nullptr, .callable = {}, .expression = nullptr});
    record owner{.output = {}, .steps = 0, .evaluations = {}};

    void SetUp() override {
        ON_CALL(intern_type, intern(_)).WillByDefault(Return(&case_type));
        ON_CALL(intern_type, intern(arm_type)).WillByDefault(Return(&arm_type));
        ON_CALL(make_primitive, make_primitive(_, _, _)).WillByDefault(Return(made));
    }
};

}

TEST_F(DefaultCaseMakerTest, TheArmsSignatureIsInternedAsTheArmType) {
    EXPECT_CALL(intern_type, intern(_)).Times(AnyNumber());
    EXPECT_CALL(intern_type, intern(arm_type)).WillOnce(Return(&arm_type));
    sut.make_case(&key_type, 2, arm_signature);
}

TEST_F(DefaultCaseMakerTest, TheCaseTakesTheSubjectEachKeyAndArmTheDefaultArmThenTheArmsArguments) {
    EXPECT_CALL(intern_type, intern(_)).Times(AnyNumber());
    const type expected{.content = function_signature{
                            .parameter_types = {&key_type, &key_type, &arm_type, &key_type, &arm_type, &arm_type,
                                                &string_type, &bool_type},
                            .return_type = &string_type}};
    EXPECT_CALL(intern_type, intern(expected)).WillOnce(Return(&case_type));
    EXPECT_CALL(make_primitive, make_primitive(_, &case_type, _)).WillOnce(Return(made));
    sut.make_case(&key_type, 2, arm_signature);
}

TEST_F(DefaultCaseMakerTest, WithNoKeysTheCaseTakesTheSubjectTheDefaultArmAndTheArmsArguments) {
    EXPECT_CALL(intern_type, intern(_)).Times(AnyNumber());
    const type expected{.content = function_signature{
                            .parameter_types = {&key_type, &arm_type, &string_type, &bool_type},
                            .return_type = &string_type}};
    EXPECT_CALL(intern_type, intern(expected)).WillOnce(Return(&case_type));
    sut.make_case(&key_type, 0, arm_signature);
}

TEST_F(DefaultCaseMakerTest, TheCaseIsNamedCase) {
    EXPECT_CALL(make_primitive, make_primitive(std::string("case"), _, _)).WillOnce(Return(made));
    sut.make_case(&key_type, 2, arm_signature);
}

TEST_F(DefaultCaseMakerTest, TheMadePrimitiveIsReturned) {
    EXPECT_EQ(sut.make_case(&key_type, 2, arm_signature), made);
}

TEST_F(DefaultCaseMakerTest, TheCallableComparesByTheKeyTypeAndAppliesTheChosenArmToTheArmsArguments) {
    function_definition::callable_t callable;
    EXPECT_CALL(make_primitive, make_primitive(_, _, _)).WillOnce(DoAll(SaveArg<2>(&callable), Return(made)));
    sut.make_case(&key_type, 1, arm_signature);
    EXPECT_CALL(compare_values, compare_values(&key_type, _, _)).WillOnce(Return(false));
    size_t passed_count = 0;
    EXPECT_CALL(apply_function, apply_function(Field(&function_value::definition, default_arm), _, _, _))
        .WillOnce([&passed_count](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
            passed_count = arguments.size();
            return std::any(std::string("applied"));
        });
    const std::vector<std::any> arguments{std::any(1),
                                          std::any(2),
                                          std::any(function_value{.definition = made, .captured = {}}),
                                          std::any(function_value{.definition = default_arm, .captured = {}}),
                                          std::any(std::string("text")),
                                          std::any(true)};
    size_t remaining_steps = 4;
    EXPECT_EQ(std::any_cast<std::string>(callable(owner, remaining_steps, arguments.data())), "applied");
    EXPECT_EQ(passed_count, 2u);
}
