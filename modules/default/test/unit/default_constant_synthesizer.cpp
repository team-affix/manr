#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/default_constant_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};

// Values are ints compared by value. The literal maker gives `literal` and records the value it was handed; the term
// writer records every term and gives `written`; the definition maker gives `made`.
struct DefaultConstantSynthesizerTest : public ::testing::Test {
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    default_constant_synthesizer<NiceMock<MockCompareValues>, NiceMock<MockMakeLiteral>, NiceMock<MockWriteTerm>,
                         NiceMock<MockMakeDefinition>>
        sut{compare_values, make_literal, write_term, make_definition};

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    function_signature signature{.parameter_types = {&bool_type, &int_type}, .return_type = &int_type};
    std::shared_ptr<const function_definition> literal = std::make_shared<const function_definition>(
        function_definition{.name = "7", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> written = std::make_shared<expression>(
        expression{.parameter_types = {}, .root = 1, .nodes = {}});
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "constant", .function_type = nullptr, .callable = {}, .expression = written});
    std::vector<int> literal_values;
    std::vector<term> terms;

    void SetUp() override {
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([this](const type*, std::any value) {
            literal_values.push_back(std::any_cast<int>(value));
            return literal;
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            terms.push_back(built);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static example make_row(bool flag, int input, int output) {
        return example{.inputs = {std::any(flag), std::any(input)}, .output = std::any(output)};
    }
};

}

TEST_F(DefaultConstantSynthesizerTest, NoRowsGiveNoConstant) {
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(DefaultConstantSynthesizerTest, RowsWithTwoOutputsGiveNoConstant) {
    EXPECT_CALL(make_literal, make_literal(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {make_row(true, 1, 7), make_row(false, 2, 8)}), nullptr);
}

TEST_F(DefaultConstantSynthesizerTest, EveryRowsOutputIsComparedWithTheFirstUnderTheReturnType) {
    EXPECT_CALL(compare_values, compare_values(&int_type, _, _)).Times(3).WillRepeatedly(Return(true));
    sut.synthesize(signature, {make_row(true, 1, 7), make_row(false, 2, 7), make_row(true, 3, 7)});
}

TEST_F(DefaultConstantSynthesizerTest, OneOutputGivesALiteralOfItThatIgnoresTheInputs) {
    EXPECT_CALL(make_literal, make_literal(&int_type, _));
    EXPECT_EQ(sut.synthesize(signature, {make_row(true, 1, 7), make_row(false, 2, 7)}), made);
    EXPECT_EQ(literal_values, (std::vector<int>{7}));
    ASSERT_EQ(terms.size(), 1u);
    const term::call* const call = std::get_if<term::call>(&terms[0].content);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, literal);
    EXPECT_TRUE(call->children.empty());
}

TEST_F(DefaultConstantSynthesizerTest, TheLiteralIsWrittenOverTheSignaturesParametersAndNamedConstant) {
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("constant", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, {make_row(true, 1, 7)}), made);
}
