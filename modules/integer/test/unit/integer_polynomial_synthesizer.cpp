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
#include "synthesizers/integer_polynomial_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::SizeIs;

using rational = boost::multiprecision::cpp_rational;
using summands_t = std::vector<std::pair<integer, term>>;
using solution_t = std::optional<std::vector<rational>>;

struct MockSolveLinear {
    using rational = boost::multiprecision::cpp_rational;
    MOCK_METHOD(solution_t, solve_linear, (std::vector<std::vector<rational>>), (const));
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

// Equations of the given number of unknowns (a degree's coefficients) plus the right-hand side.
MATCHER_P(HasUnknowns, unknown_count, "") {
    return !arg.empty() && arg.front().size() == static_cast<size_t>(unknown_count) + 1;
}

// Signature (integer) → integer unless a test says otherwise. The solver answers 1 + 2·x + 3·x² by default; the sum
// writer keeps the summands and constant it is handed.
struct IntegerPolynomialSynthesizerTest : public ::testing::Test {
    NiceMock<MockSolveLinear> solve_linear;
    NiceMock<MockWriteSum> write_sum;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    std::shared_ptr<const function_definition> multiply = std::make_shared<const function_definition>(
        function_definition{.name = "multiply", .function_type = nullptr, .callable = {}, .expression = nullptr});
    integer_polynomial_synthesizer<NiceMock<MockSolveLinear>, NiceMock<MockWriteSum>, NiceMock<MockWriteTerm>,
                                   NiceMock<MockMakeDefinition>>
        sut{solve_linear, write_sum, write_term, make_definition, &integer_type, multiply, 3};

    function_signature signature{.parameter_types = {&integer_type}, .return_type = &integer_type};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "polynomial", .function_type = nullptr, .callable = {}, .expression = nullptr});
    summands_t handed_summands;
    integer handed_constant;

    void SetUp() override {
        ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(solution_t(std::vector<rational>{1, 2, 3})));
        ON_CALL(write_sum, write_sum(_, _)).WillByDefault([this](summands_t summands, integer constant) {
            handed_summands = std::move(summands);
            handed_constant = std::move(constant);
            return term{.content = term::param{.index = 0}};
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault(Return(written));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    // One single-input row per input, its output y = 1 + 2·x + 3·x².
    static std::vector<example> make_rows(std::vector<int> inputs) {
        std::vector<example> rows;
        for (const int input : inputs)
            rows.push_back(example{.inputs = {std::any(integer(input))},
                                   .output = std::any(integer(1 + 2 * input + 3 * input * input))});
        return rows;
    }
};

}

TEST_F(IntegerPolynomialSynthesizerTest, SolvesDegreeTwoForThePowersOfTheInput) {
    const std::vector<std::vector<rational>> equations{
        {1, 0, 0, 1}, {1, 1, 1, 6}, {1, 2, 4, 17}, {1, -1, 1, 2}};
    EXPECT_CALL(solve_linear, solve_linear(equations));
    sut.synthesize(signature, make_rows({0, 1, 2, -1}));
}

TEST_F(IntegerPolynomialSynthesizerTest, DegreeTwoIsNotTriedOnThreeDistinctInputs) {
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, RepeatedInputsDoNotCountTowardTheDistinctInputs) {
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 2, 1})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, DegreeThreeNeedsFiveDistinctInputs) {
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(3))).WillOnce(Return(solution_t(std::vector<rational>{1, 2, 0})));
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(4))).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 3})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, AZeroLeadingCoefficientMovesOnToTheNextDegree) {
    InSequence in_order;
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(3))).WillOnce(Return(solution_t(std::vector<rational>{1, 2, 0})));
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(4)))
        .WillOnce(Return(solution_t(std::vector<rational>{0, 0, 0, 5})));
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 3, 4})), made);
}

TEST_F(IntegerPolynomialSynthesizerTest, TheLowestDegreeThatFitsIsTakenAndNoHigherIsTried) {
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(3)));
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(4))).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 3, 4})), made);
}

TEST_F(IntegerPolynomialSynthesizerTest, AnUnsolvableSystemMovesOnToTheNextDegree) {
    InSequence in_order;
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(3))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(4)))
        .WillOnce(Return(solution_t(std::vector<rational>{0, 0, 0, 5})));
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 3, 4})), made);
}

TEST_F(IntegerPolynomialSynthesizerTest, ANonIntegralCoefficientIsRejected) {
    EXPECT_CALL(solve_linear, solve_linear(_))
        .WillRepeatedly(Return(solution_t(std::vector<rational>{1, rational(1, 2), 3})));
    EXPECT_CALL(write_sum, write_sum(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 3})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, ANonIntegralConstantIsRejected) {
    EXPECT_CALL(solve_linear, solve_linear(_))
        .WillRepeatedly(Return(solution_t(std::vector<rational>{rational(1, 3), 2, 3})));
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, 3})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, NoDegreeAboveTheMaximumIsTried) {
    integer_polynomial_synthesizer<NiceMock<MockSolveLinear>, NiceMock<MockWriteSum>, NiceMock<MockWriteTerm>,
                                   NiceMock<MockMakeDefinition>>
        capped{solve_linear, write_sum, write_term, make_definition, &integer_type, multiply, 2};
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(3))).WillOnce(Return(solution_t(std::vector<rational>{1, 2, 0})));
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(4))).Times(0);
    EXPECT_EQ(capped.synthesize(signature, make_rows({0, 1, 2, 3, 4})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, WritesEachCoefficientWithItsPowerOfTheInput) {
    sut.synthesize(signature, make_rows({0, 1, 2, -1}));
    ASSERT_EQ(handed_summands.size(), 2u);
    EXPECT_EQ(handed_summands[0].first, integer(2));
    EXPECT_EQ(std::get<term::param>(handed_summands[0].second.content).index, 0u);
    EXPECT_EQ(handed_summands[1].first, integer(3));
    const term::call& squared = std::get<term::call>(handed_summands[1].second.content);
    EXPECT_EQ(squared.definition, multiply);
    ASSERT_EQ(squared.children.size(), 2u);
    EXPECT_EQ(std::get<term::param>(squared.children[0].content).index, 0u);
    EXPECT_EQ(std::get<term::param>(squared.children[1].content).index, 0u);
}

TEST_F(IntegerPolynomialSynthesizerTest, WritesTheFirstUnknownAsTheConstant) {
    sut.synthesize(signature, make_rows({0, 1, 2, -1}));
    EXPECT_EQ(handed_constant, integer(1));
}

TEST_F(IntegerPolynomialSynthesizerTest, MakesThePolynomialDefinitionOverTheSignaturesParameters) {
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("polynomial", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, make_rows({0, 1, 2, -1})), made);
}

TEST_F(IntegerPolynomialSynthesizerTest, AtOneDegreeTheFirstIntegerInputThatFitsIsTaken) {
    const function_signature two_inputs{.parameter_types = {&boolean_type, &integer_type, &integer_type},
                                        .return_type = &integer_type};
    std::vector<example> rows;
    for (const int input : {0, 1, 2, 3})
        rows.push_back(example{.inputs = {std::any(true), std::any(integer(input)), std::any(integer(input * 2))},
                               .output = std::any(integer(input * input))});
    InSequence in_order;
    EXPECT_CALL(solve_linear, solve_linear(_)).WillOnce(Return(std::nullopt));
    EXPECT_CALL(solve_linear, solve_linear(_)).WillOnce(Return(solution_t(std::vector<rational>{0, 0, 1})));
    EXPECT_EQ(sut.synthesize(two_inputs, rows), made);
    ASSERT_THAT(handed_summands, SizeIs(2));
    EXPECT_EQ(std::get<term::param>(handed_summands[0].second.content).index, 2u);
}

TEST_F(IntegerPolynomialSynthesizerTest, EveryInputIsTriedAtOneDegreeBeforeTheNextDegree) {
    const function_signature two_inputs{.parameter_types = {&integer_type, &integer_type},
                                        .return_type = &integer_type};
    std::vector<example> rows;
    for (const int input : {0, 1, 2, 3, 4})
        rows.push_back(example{.inputs = {std::any(integer(input)), std::any(integer(input + 10))},
                               .output = std::any(integer(0))});
    InSequence in_order;
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(3))).Times(2).WillRepeatedly(Return(std::nullopt));
    EXPECT_CALL(solve_linear, solve_linear(HasUnknowns(4))).Times(2).WillRepeatedly(Return(std::nullopt));
    EXPECT_EQ(sut.synthesize(two_inputs, rows), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, ANonIntegerReturnTypeGivesNothingWithoutSolving) {
    const function_signature boolean_signature{.parameter_types = {&integer_type}, .return_type = &boolean_type};
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(boolean_signature, make_rows({0, 1, 2, 3})), nullptr);
}

TEST_F(IntegerPolynomialSynthesizerTest, NoIntegerInputGivesNothingWithoutSolving) {
    const function_signature boolean_input{.parameter_types = {&boolean_type}, .return_type = &integer_type};
    std::vector<example> rows;
    for (int index = 0; index < 5; ++index)
        rows.push_back(example{.inputs = {std::any(index % 2 == 0)}, .output = std::any(integer(index))});
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(boolean_input, rows), nullptr);
}
