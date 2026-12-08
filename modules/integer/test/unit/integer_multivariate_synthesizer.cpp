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
#include "synthesizers/integer_multivariate_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using rational = boost::multiprecision::cpp_rational;
using summands_t = std::vector<std::pair<integer, term>>;
using equations_t = std::vector<std::vector<rational>>;
using solution_t = std::optional<std::vector<rational>>;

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

// Signature (integer, integer) → integer. At degree 2 the monomials are, in order, 1, y, y², x, xy, x², so a degree-2
// solution has six coefficients. The solver gives nothing unless a test says so; the sum writer keeps the summands
// (printed with `mul` for the multiply definition) and the constant it is handed.
struct IntegerMultivariateSynthesizerTest : public ::testing::Test {
    NiceMock<MockSolveLinear> solve_linear;
    NiceMock<MockWriteSum> write_sum;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    std::shared_ptr<const function_definition> multiply = make_named("mul");

    function_signature signature{.parameter_types = {&integer_type, &integer_type}, .return_type = &integer_type};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_named("multivariate");
    summands_t handed_summands;
    integer handed_constant;

    using sut_t = integer_multivariate_synthesizer<NiceMock<MockSolveLinear>, NiceMock<MockWriteSum>,
                                                   NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;

    void SetUp() override {
        ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(solution_t{}));
        ON_CALL(write_sum, write_sum(_, _)).WillByDefault([this](summands_t summands, integer constant) {
            handed_summands = std::move(summands);
            handed_constant = std::move(constant);
            return term{.content = term::param{.index = 0}};
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault(Return(written));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    sut_t make_sut(size_t max_total_degree) {
        return sut_t{solve_linear, write_sum, write_term, make_definition, &integer_type, multiply, max_total_degree};
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    // `count` rows over (x, y) = (row + 1, 2·row + 3), each giving 0; the solver is mocked, so outputs only feed it.
    static std::vector<example> make_rows(size_t count) {
        std::vector<example> rows;
        for (size_t row = 0; row < count; ++row)
            rows.push_back(example{.inputs = {std::any(integer(int(row) + 1)), std::any(integer(2 * int(row) + 3))},
                                   .output = std::any(integer(0))});
        return rows;
    }
    static solution_t make_solution(std::vector<rational> coefficients) {
        return solution_t(std::move(coefficients));
    }
    static std::string print_term(const term& printed) {
        if (const term::param* const param = std::get_if<term::param>(&printed.content))
            return "x" + std::to_string(param->index);
        const term::call& call = std::get<term::call>(printed.content);
        return call.definition->name + "(" + print_term(call.children[0]) + "," + print_term(call.children[1]) + ")";
    }
    std::vector<std::string> print_summands() const {
        std::vector<std::string> printed;
        for (const auto& [coefficient, summand] : handed_summands)
            printed.push_back(coefficient.str() + "*" + print_term(summand));
        return printed;
    }
};

}

TEST_F(IntegerMultivariateSynthesizerTest, ANonIntegerReturnTypeGivesNothing) {
    const sut_t sut = make_sut(3);
    const function_signature boolean_signature{.parameter_types = signature.parameter_types,
                                               .return_type = &boolean_type};
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(boolean_signature, make_rows(12)), nullptr);
}

TEST_F(IntegerMultivariateSynthesizerTest, FewerThanTwoIntegerInputsGiveNothing) {
    const sut_t sut = make_sut(3);
    const function_signature one_integer{.parameter_types = {&integer_type, &boolean_type},
                                         .return_type = &integer_type};
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(one_integer, make_rows(12)), nullptr);
}

TEST_F(IntegerMultivariateSynthesizerTest, ADegreeNeedsTwoRowsMoreThanItHasMonomials) {
    const sut_t sut = make_sut(3);
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows(7)), nullptr);
}

TEST_F(IntegerMultivariateSynthesizerTest, EachRowIsAnEquationOfItsMonomialsValuesAndItsOutput) {
    const sut_t sut = make_sut(2);
    std::vector<example> rows = make_rows(8);
    rows[0] = example{.inputs = {std::any(integer(2)), std::any(integer(3))}, .output = std::any(integer(9))};
    EXPECT_CALL(solve_linear, solve_linear(_)).WillOnce([](equations_t equations) {
        EXPECT_EQ(equations.size(), 8u);
        EXPECT_EQ(equations[0], (std::vector<rational>{1, 3, 9, 2, 6, 4, 9}));
        return solution_t{};
    });
    sut.synthesize(signature, rows);
}

TEST_F(IntegerMultivariateSynthesizerTest, NonzeroMonomialsAreWrittenAsASumWithTheConstant) {
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({3, 0, 0, -2, 1, 0})));
    const sut_t sut = make_sut(3);
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("multivariate", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, make_rows(8)), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"-2*x0", "1*mul(x0,x1)"}));
    EXPECT_EQ(handed_constant, integer(3));
}

TEST_F(IntegerMultivariateSynthesizerTest, APowerIsAProductOfTheInputWithItself) {
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({0, 0, 1, 0, 0, 0})));
    const sut_t sut = make_sut(2);
    EXPECT_EQ(sut.synthesize(signature, make_rows(8)), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"1*mul(x1,x1)"}));
    EXPECT_EQ(handed_constant, integer(0));
}

TEST_F(IntegerMultivariateSynthesizerTest, ASolutionWithNoMonomialOfTheFullDegreeGivesNothing) {
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({1, 2, 0, 3, 0, 0})));
    const sut_t sut = make_sut(2);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, make_rows(8)), nullptr);
}

TEST_F(IntegerMultivariateSynthesizerTest, AFractionalCoefficientGivesNothing) {
    ON_CALL(solve_linear, solve_linear(_))
        .WillByDefault(Return(make_solution({0, 0, 0, 0, rational(1, 2), 0})));
    const sut_t sut = make_sut(2);
    EXPECT_EQ(sut.synthesize(signature, make_rows(8)), nullptr);
}

TEST_F(IntegerMultivariateSynthesizerTest, TheLowestDegreeThatFitsIsProposed) {
    EXPECT_CALL(solve_linear, solve_linear(_)).WillOnce(Return(make_solution({0, 0, 0, 0, 1, 0})));
    const sut_t sut = make_sut(3);
    EXPECT_EQ(sut.synthesize(signature, make_rows(12)), made);
}

TEST_F(IntegerMultivariateSynthesizerTest, AHigherDegreeIsTriedWhenALowerOneFails) {
    std::vector<rational> cubic(10, 0);
    cubic[9] = 1;
    EXPECT_CALL(solve_linear, solve_linear(_))
        .WillOnce(Return(solution_t{}))
        .WillOnce([&cubic](equations_t equations) {
            EXPECT_EQ(equations.front().size(), 11u);
            return make_solution(cubic);
        });
    const sut_t sut = make_sut(3);
    EXPECT_EQ(sut.synthesize(signature, make_rows(12)), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"1*mul(mul(x0,x0),x0)"}));
}

TEST_F(IntegerMultivariateSynthesizerTest, NoDegreeAboveTheMaxIsTried) {
    EXPECT_CALL(solve_linear, solve_linear(_)).Times(1);
    const sut_t sut = make_sut(2);
    EXPECT_EQ(sut.synthesize(signature, make_rows(12)), nullptr);
}

TEST_F(IntegerMultivariateSynthesizerTest, OnlyIntegerInputsAreVariables) {
    ON_CALL(solve_linear, solve_linear(_)).WillByDefault(Return(make_solution({0, 0, 0, 0, 1, 0})));
    const sut_t sut = make_sut(2);
    const function_signature mixed{.parameter_types = {&integer_type, &boolean_type, &integer_type},
                                   .return_type = &integer_type};
    std::vector<example> rows;
    for (const example& row : make_rows(8))
        rows.push_back(example{.inputs = {row.inputs[0], std::any(true), row.inputs[1]}, .output = row.output});
    EXPECT_EQ(sut.synthesize(mixed, rows), made);
    EXPECT_EQ(print_summands(), (std::vector<std::string>{"1*mul(x0,x2)"}));
}
