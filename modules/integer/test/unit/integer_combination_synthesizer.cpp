#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/integer_combination_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using rational = boost::multiprecision::cpp_rational;
using summands_t = std::vector<std::pair<integer, term>>;
using equations_t = std::vector<std::vector<rational>>;
using solution_t = std::optional<std::vector<rational>>;
using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockSolveLinear {
    using rational = boost::multiprecision::cpp_rational;
    MOCK_METHOD(solution_t, solve_linear, (equations_t), (const));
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

// Signature integer → integer over the inputs 1, 2, 3, 4 and the outputs 3, 5, 7, 9 (2·x + 1). Banked terms are
// named calls with no children. The solver gives nothing unless a test says so; the sum writer keeps the summands
// and constant it is handed.
struct IntegerCombinationSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockSolveLinear> solve_linear;
    NiceMock<MockWriteSum> write_sum;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type boolean_type{.content = std::type_index(typeid(bool))};

    function_signature signature{.parameter_types = {&integer_type}, .return_type = &integer_type};
    std::vector<example> rows = make_rows({3, 5, 7, 9});
    bank_t bank;
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_named("combination");
    summands_t handed_summands;
    integer handed_constant;

    using sut_t = integer_combination_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockSolveLinear>,
                                                  NiceMock<MockWriteSum>, NiceMock<MockWriteTerm>,
                                                  NiceMock<MockMakeDefinition>>;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(solution_t{}));
        ON_CALL(write_sum, write_sum(_, _)).WillByDefault([this](summands_t summands, integer constant) {
            handed_summands = std::move(summands);
            handed_constant = std::move(constant);
            return term{.content = term::param{.index = 0}};
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault(Return(written));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    sut_t make_sut(size_t max_combined, size_t max_features) {
        return sut_t{enumerate_terms, solve_linear, write_sum, write_term, make_definition, &integer_type,
                     max_combined,    max_features};
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    default_banked_term make_feature(std::string name, std::vector<int> values, size_t size) const {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(integer(value)));
        return default_banked_term{
            .built = term{.content = term::call{.definition = make_named(std::move(name)), .children = {}}},
            .value_type = &integer_type,
            .values = std::move(held),
            .size = size};
    }
    static std::vector<example> make_rows(std::vector<int> outputs) {
        std::vector<example> made_rows;
        for (size_t row = 0; row < outputs.size(); ++row)
            made_rows.push_back(
                example{.inputs = {std::any(integer(int(row) + 1))}, .output = std::any(integer(outputs[row]))});
        return made_rows;
    }
    static solution_t make_solution(std::vector<rational> coefficients) {
        return solution_t(std::move(coefficients));
    }
    std::vector<std::string> print_summands() const {
        std::vector<std::string> printed;
        for (const auto& [coefficient, summand] : handed_summands)
            printed.push_back(coefficient.str() + "*" + std::get<term::call>(summand.content).definition->name);
        return printed;
    }
};

}

TEST_F(IntegerCombinationSynthesizerTest, ANonIntegerReturnTypeGivesNothing) {
    const sut_t sut = make_sut(3, 40);
    const function_signature boolean_signature{.parameter_types = {&integer_type}, .return_type = &boolean_type};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(boolean_signature, rows), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, NoRowsGiveNothing) {
    const sut_t sut = make_sut(3, 40);
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, SolvesTheConstantAndCoefficientFromEachRowsFeatureValueAndOutput) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1)};
    const sut_t sut = make_sut(3, 40);
    EXPECT_CALL(solve_linear, solve_linear(equations_t{{1, 1, 3}, {1, 2, 5}, {1, 3, 7}, {1, 4, 9}}))
        .WillOnce(Return(make_solution({1, 2})));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(IntegerCombinationSynthesizerTest, CoefficientsThatGiveEveryOutputAreWrittenAsASum) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1)};
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({1, 2})));
    const sut_t sut = make_sut(3, 40);
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("combination", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"2*x"}));
    EXPECT_EQ(handed_constant, integer(1));
}

TEST_F(IntegerCombinationSynthesizerTest, CoefficientsThatMissARowGiveNothing) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1)};
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({0, 2})));
    const sut_t sut = make_sut(3, 40);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, AFractionalCoefficientGivesNothing) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1)};
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({1, rational(1, 2)})));
    const sut_t sut = make_sut(3, 40);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, AZeroCoefficientGivesNothing) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1)};
    rows = make_rows({5, 5, 5, 5});
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({5, 0})));
    const sut_t sut = make_sut(3, 40);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, ConstantAndNonIntegerTermsAreNoFeatures) {
    bank = {make_feature("constant", {6, 6, 6, 6}, 1),
            default_banked_term{.built = term{.content = term::param{.index = 0}},
                        .value_type = &boolean_type,
                        .values = {std::any(true), std::any(false), std::any(true), std::any(false)},
                        .size = 1}};
    const sut_t sut = make_sut(3, 40);
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, OneFeatureNeedsAtLeastThreeRows) {
    bank = {make_feature("x", {1, 2}, 1)};
    const sut_t sut = make_sut(3, 40);
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows({3, 5})), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, AFeatureNoSmallerThanTheBestIsNotSolved) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1), make_feature("large", {2, 4, 6, 8}, 5)};
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({1, 2})));
    const sut_t sut = make_sut(1, 40);
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(1);
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"2*x"}));
}

TEST_F(IntegerCombinationSynthesizerTest, ASingleFeatureIsTriedFromTheWholeBankBeyondTheMaxFeatures) {
    bank = {make_feature("square", {1, 4, 9, 16}, 3), make_feature("x", {1, 2, 3, 4}, 1)};
    EXPECT_CALL(solve_linear, solve_linear(_))
        .WillOnce(Return(solution_t{}))
        .WillOnce(Return(make_solution({1, 2})));
    const sut_t sut = make_sut(1, 1);
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"2*x"}));
}

TEST_F(IntegerCombinationSynthesizerTest, TwoFeaturesAreCombinedWhenNoneAloneGivesTheOutputs) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1), make_feature("square", {1, 4, 9, 16}, 1)};
    rows = make_rows({2, 6, 12, 20});
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault([](equations_t equations) {
        const bool pair = equations.front().size() == 4;
        return pair ? make_solution({0, 1, 1}) : solution_t{};
    });
    const sut_t sut = make_sut(3, 40);
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"1*x", "1*square"}));
    EXPECT_EQ(handed_constant, integer(0));
}

TEST_F(IntegerCombinationSynthesizerTest, CombinationsOfTwoOrMoreChooseOnlyAmongTheMaxFeatures) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1), make_feature("square", {1, 4, 9, 16}, 1)};
    rows = make_rows({2, 6, 12, 20});
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault([](equations_t equations) {
        const bool pair = equations.front().size() == 4;
        return pair ? make_solution({0, 1, 1}) : solution_t{};
    });
    const sut_t sut = make_sut(3, 1);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(IntegerCombinationSynthesizerTest, NoMoreFeaturesThanTheMaxCombinedAreCombined) {
    bank = {make_feature("x", {1, 2, 3, 4}, 1), make_feature("square", {1, 4, 9, 16}, 1)};
    rows = make_rows({2, 6, 12, 20});
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault([](equations_t equations) {
        const bool pair = equations.front().size() == 4;
        return pair ? make_solution({0, 1, 1}) : solution_t{};
    });
    const sut_t sut = make_sut(1, 40);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
