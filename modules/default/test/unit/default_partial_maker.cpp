#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/default_partial_maker.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using definition_t = std::shared_ptr<const function_definition>;

struct MockInternType {
    MOCK_METHOD(const type*, intern, (type), ());
};
struct MockMakePrimitive {
    MOCK_METHOD(definition_t, make_primitive, (std::string, const type*, function_definition::callable_t), (const));
};

// Interning hands back stored copies of what it is given, in order.
struct DefaultPartialMakerTest : public ::testing::Test {
    NiceMock<MockInternType> intern_type;
    NiceMock<MockMakePrimitive> make_primitive;
    default_partial_maker<NiceMock<MockInternType>, NiceMock<MockMakePrimitive>> sut{intern_type, make_primitive};
    type integer_type{.content = std::type_index(typeid(int))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    type applied_type{.content = function_signature{.parameter_types = {&integer_type, &boolean_type, &integer_type},
                                                    .return_type = &boolean_type}};
    std::vector<std::unique_ptr<type>> interned;

    void SetUp() override {
        ON_CALL(intern_type, intern(_)).WillByDefault([this](type made) {
            interned.push_back(std::make_unique<type>(made));
            return interned.back().get();
        });
        ON_CALL(make_primitive, make_primitive(_, _, _))
            .WillByDefault([](std::string name, const type* function_type, function_definition::callable_t callable) {
                return std::make_shared<const function_definition>(function_definition{
                    .name = std::move(name), .function_type = function_type, .callable = std::move(callable),
                    .expression = nullptr});
            });
    }
};

}

TEST_F(DefaultPartialMakerTest, TheFunctionAndItsFirstArgumentsGiveTheFunctionOfTheRest) {
    const definition_t made = sut.make_partial(&applied_type, 1);
    EXPECT_EQ(made->name, "partial");
    const function_signature& partial = std::get<function_signature>(made->function_type->content);
    EXPECT_EQ(partial.parameter_types, (std::vector<const type*>{&applied_type, &integer_type}));
    const function_signature& rest = std::get<function_signature>(partial.return_type->content);
    EXPECT_EQ(rest.parameter_types, (std::vector<const type*>{&boolean_type, &integer_type}));
    EXPECT_EQ(rest.return_type, &boolean_type);
}

TEST_F(DefaultPartialMakerTest, ItsCallableCapturesAsManyArgumentsAsItWasMadeFor) {
    const definition_t made = sut.make_partial(&applied_type, 2);
    const std::any arguments[] = {std::any(function_value{.definition = made, .captured = {}}), std::any(1),
                                  std::any(true)};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    EXPECT_EQ(std::any_cast<function_value>(made->callable(owner, remaining_steps, arguments)).captured.size(), 2u);
}
