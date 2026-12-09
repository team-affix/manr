#include <any>
#include <cstddef>
#include <memory>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/default_case_callable.hpp"

namespace {

using ::testing::_;
using ::testing::Field;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

// Two keys, 1 and 2, then a default arm, then two arguments, 10 and 20. Values compare equal when their ints are
// equal. The applier returns the name of the definition the arm applies.
struct DefaultCaseCallableTest : public ::testing::Test {
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockApplyFunction> apply_function;
    type key_type{.content = std::type_index(typeid(int))};
    default_case_callable<NiceMock<MockCompareValues>, NiceMock<MockApplyFunction>> sut{compare_values, apply_function,
                                                                                &key_type, 2, 2};

    std::shared_ptr<const function_definition> first_arm = make_arm("first");
    std::shared_ptr<const function_definition> second_arm = make_arm("second");
    std::shared_ptr<const function_definition> default_arm = make_arm("default");
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 9;

    void SetUp() override {
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value& applied, record&, size_t&, const std::vector<std::any>&) {
                return std::any(applied.definition->name);
            });
    }
    static std::shared_ptr<const function_definition> make_arm(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    std::vector<std::any> make_arguments(int subject) {
        return {std::any(subject),
                std::any(1),
                std::any(function_value{.definition = first_arm, .captured = {}}),
                std::any(2),
                std::any(function_value{.definition = second_arm, .captured = {}}),
                std::any(function_value{.definition = default_arm, .captured = {}}),
                std::any(10),
                std::any(20)};
    }
    std::string run(int subject) {
        const std::vector<std::any> arguments = make_arguments(subject);
        return std::any_cast<std::string>(sut(owner, remaining_steps, arguments.data()));
    }
};

}

TEST_F(DefaultCaseCallableTest, TheArmOfTheFirstKeyAppliesWhenTheSubjectEqualsIt) {
    EXPECT_EQ(run(1), "first");
}

TEST_F(DefaultCaseCallableTest, TheArmOfALaterKeyAppliesWhenTheSubjectEqualsIt) {
    EXPECT_EQ(run(2), "second");
}

TEST_F(DefaultCaseCallableTest, TheDefaultArmAppliesWhenNoKeyEqualsTheSubject) {
    EXPECT_EQ(run(3), "default");
}

TEST_F(DefaultCaseCallableTest, WhenTwoKeysEqualTheSubjectTheFirstWins) {
    std::vector<std::any> arguments = make_arguments(1);
    arguments[3] = std::any(1);
    EXPECT_EQ(std::any_cast<std::string>(sut(owner, remaining_steps, arguments.data())), "first");
}

TEST_F(DefaultCaseCallableTest, TheSubjectIsComparedWithEachKeyInOrderByTheKeyType) {
    InSequence in_order;
    EXPECT_CALL(compare_values, compare_values(&key_type, _, _))
        .WillOnce([](const type*, const std::any& left, const std::any& right) {
            EXPECT_EQ(std::any_cast<int>(left), 3);
            EXPECT_EQ(std::any_cast<int>(right), 1);
            return false;
        });
    EXPECT_CALL(compare_values, compare_values(&key_type, _, _))
        .WillOnce([](const type*, const std::any& left, const std::any& right) {
            EXPECT_EQ(std::any_cast<int>(left), 3);
            EXPECT_EQ(std::any_cast<int>(right), 2);
            return false;
        });
    EXPECT_EQ(run(3), "default");
}

TEST_F(DefaultCaseCallableTest, NoKeyAfterTheMatchIsCompared) {
    EXPECT_CALL(compare_values, compare_values(_, _, _)).WillOnce(Return(true));
    EXPECT_EQ(run(1), "first");
}

TEST_F(DefaultCaseCallableTest, OnlyTheChosenArmIsApplied) {
    EXPECT_CALL(apply_function, apply_function(Field(&function_value::definition, second_arm), _, _, _))
        .WillOnce(Return(std::any(std::string("second"))));
    EXPECT_CALL(apply_function, apply_function(Field(&function_value::definition, first_arm), _, _, _)).Times(0);
    EXPECT_CALL(apply_function, apply_function(Field(&function_value::definition, default_arm), _, _, _)).Times(0);
    run(2);
}

TEST_F(DefaultCaseCallableTest, TheArmIsAppliedToTheArgumentsAfterTheDefaultArm) {
    std::vector<int> passed;
    EXPECT_CALL(apply_function, apply_function(_, _, _, _))
        .WillOnce([&passed](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
            for (const std::any& argument : arguments)
                passed.push_back(std::any_cast<int>(argument));
            return std::any(std::string("applied"));
        });
    run(1);
    EXPECT_EQ(passed, (std::vector<int>{10, 20}));
}

TEST_F(DefaultCaseCallableTest, TheArmIsAppliedWithTheOwnerAndTheRemainingSteps) {
    EXPECT_CALL(apply_function, apply_function(_, Ref(owner), Ref(remaining_steps), _))
        .WillOnce(Return(std::any(std::string("applied"))));
    run(1);
}

TEST_F(DefaultCaseCallableTest, TheArmsResultIsReturned) {
    EXPECT_CALL(apply_function, apply_function(_, _, _, _)).WillOnce(Return(std::any(std::string("result"))));
    EXPECT_EQ(run(1), "result");
}

TEST_F(DefaultCaseCallableTest, WithNoKeysTheDefaultArmAlwaysAppliesAndNothingIsCompared) {
    default_case_callable<NiceMock<MockCompareValues>, NiceMock<MockApplyFunction>> keyless{compare_values,
                                                                                            apply_function,
                                                                                    &key_type, 0, 1};
    EXPECT_CALL(compare_values, compare_values(_, _, _)).Times(0);
    std::vector<int> passed;
    EXPECT_CALL(apply_function, apply_function(Field(&function_value::definition, default_arm), _, _, _))
        .WillOnce([&passed](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
            for (const std::any& argument : arguments)
                passed.push_back(std::any_cast<int>(argument));
            return std::any(std::string("default"));
        });
    const std::vector<std::any> arguments{std::any(5),
                                          std::any(function_value{.definition = default_arm, .captured = {}}),
                                          std::any(10)};
    EXPECT_EQ(std::any_cast<std::string>(keyless(owner, remaining_steps, arguments.data())), "default");
    EXPECT_EQ(passed, (std::vector<int>{10}));
}

TEST_F(DefaultCaseCallableTest, WithNoArgumentsTheArmIsAppliedToNone) {
    default_case_callable<NiceMock<MockCompareValues>, NiceMock<MockApplyFunction>> argumentless{
        compare_values, apply_function, &key_type, 1, 0};
    size_t passed_count = 99;
    EXPECT_CALL(apply_function, apply_function(Field(&function_value::definition, first_arm), _, _, _))
        .WillOnce([&passed_count](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
            passed_count = arguments.size();
            return std::any(std::string("first"));
        });
    const std::vector<std::any> arguments{std::any(1), std::any(1),
                                          std::any(function_value{.definition = first_arm, .captured = {}}),
                                          std::any(function_value{.definition = default_arm, .captured = {}})};
    argumentless(owner, remaining_steps, arguments.data());
    EXPECT_EQ(passed_count, 0u);
}
