#include <any>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/integer_affine_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using rational = boost::multiprecision::cpp_rational;
using summands_t = std::vector<std::pair<integer, term>>;

struct MockSolveLinear {
    using rational = boost::multiprecision::cpp_rational;
    MOCK_METHOD(std::optional<std::vector<rational>>, solve_linear, (std::vector<std::vector<rational>>), (const));
};
struct MockWriteSum {
    MOCK_METHOD(term, write_sum, (summands_t, integer), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature (integer, boolean, integer) → integer. The solver answers 7 + 2·x0 − 3·x2 by default; the sum writer
// keeps the summands and constant it is handed.
struct IntegerAffineSynthesizerTest : public ::testing::Test {
    NiceMock<MockSolveLinear> solve_linear;
    NiceMock<MockWriteSum> write_sum;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    integer_affine_synthesizer<NiceMock<MockSolveLinear>, NiceMock<MockWriteSum>, NiceMock<MockWriteTerm>,
                               NiceMock<MockMakeDefinition>>
        sut{solve_linear, write_sum, write_term, make_definition, &integer_type};

    function_signature signature{.parameter_types = {&integer_type, &boolean_type, &integer_type},
                                 .return_type = &integer_type};
    std::vector<example> rows{
        example{.inputs = {std::any(integer(1)), std::any(true), std::any(integer(2))}, .output = std::any(integer(3))},
        example{.inputs = {std::any(integer(4)), std::any(false), std::any(integer(5))},
                .output = std::any(integer(0))}};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "affine", .function_type = nullptr, .callable = {}, .expression = nullptr});
    summands_t handed_summands;
    integer handed_constant;

    void SetUp() override {
        ON_CALL(solve_linear, solve_linear(_))
            .WillByDefault(Return(std::optional<std::vector<rational>>(std::vector<rational>{7, 2, -3})));
        ON_CALL(write_sum, write_sum(_, _)).WillByDefault([this](summands_t summands, integer constant) {
            handed_summands = std::move(summands);
            handed_constant = std::move(constant);
            return term{.content = term::param{.index = 0}};
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault(Return(written));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
};

}

TEST_F(IntegerAffineSynthesizerTest, SolvesForTheConstantAndOneCoefficientPerIntegerInput) {
    const std::vector<std::vector<rational>> equations{{1, 1, 2, 3}, {1, 4, 5, 0}};
    EXPECT_CALL(solve_linear, solve_linear(equations));
    sut.synthesize(signature, rows);
}

TEST_F(IntegerAffineSynthesizerTest, WritesEachCoefficientWithItsIntegerInputsParam) {
    sut.synthesize(signature, rows);
    ASSERT_EQ(handed_summands.size(), 2u);
    EXPECT_EQ(handed_summands[0].first, integer(2));
    EXPECT_EQ(std::get<term::param>(handed_summands[0].second.content).index, 0u);
    EXPECT_EQ(handed_summands[1].first, integer(-3));
    EXPECT_EQ(std::get<term::param>(handed_summands[1].second.content).index, 2u);
}

TEST_F(IntegerAffineSynthesizerTest, WritesTheFirstUnknownAsTheConstant) {
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed_constant, integer(7));
}

TEST_F(IntegerAffineSynthesizerTest, MakesTheAffineDefinitionOverTheSignaturesParameters) {
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("affine", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(IntegerAffineSynthesizerTest, AFunctionOfNoIntegerInputSolvesForTheConstantAlone) {
    const function_signature constant_signature{.parameter_types = {&boolean_type}, .return_type = &integer_type};
    const std::vector<example> constant_rows{example{.inputs = {std::any(true)}, .output = std::any(integer(4))}};
    const std::vector<std::vector<rational>> equations{{1, 4}};
    EXPECT_CALL(solve_linear, solve_linear(equations))
        .WillOnce(Return(std::optional<std::vector<rational>>(std::vector<rational>{4})));
    EXPECT_EQ(sut.synthesize(constant_signature, constant_rows), made);
    EXPECT_TRUE(handed_summands.empty());
    EXPECT_EQ(handed_constant, integer(4));
}

TEST_F(IntegerAffineSynthesizerTest, ANonIntegerReturnTypeGivesNothingWithoutSolving) {
    const function_signature boolean_signature{.parameter_types = {&integer_type}, .return_type = &boolean_type};
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(boolean_signature, {}), nullptr);
}

TEST_F(IntegerAffineSynthesizerTest, NoRowsGiveNothingWithoutSolving) {
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(IntegerAffineSynthesizerTest, AnUnsolvableSystemGivesNothing) {
    EXPECT_CALL(solve_linear, solve_linear(_)).WillOnce(Return(std::nullopt));
    EXPECT_CALL(write_sum, write_sum(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerAffineSynthesizerTest, ANonIntegralCoefficientGivesNothing) {
    EXPECT_CALL(solve_linear, solve_linear(_))
        .WillOnce(Return(std::optional<std::vector<rational>>(std::vector<rational>{7, rational(1, 2), -3})));
    EXPECT_CALL(write_sum, write_sum(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerAffineSynthesizerTest, ANonIntegralConstantGivesNothing) {
    EXPECT_CALL(solve_linear, solve_linear(_))
        .WillOnce(Return(std::optional<std::vector<rational>>(std::vector<rational>{rational(1, 3), 2, -3})));
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
