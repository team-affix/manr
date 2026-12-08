#ifndef INTEGER_POLYNOMIAL_SYNTHESIZER_HPP
#define INTEGER_POLYNOMIAL_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The highest degree tried, unless the caller says otherwise.
inline constexpr size_t k_integer_default_max_degree = 3;

// Proposes a polynomial of degree 2 or more in one integer input, c0 + c1·x + … + cd·x^d, with integer coefficients
// found exactly from the rows: the lowest degree first, then the first input. A degree is tried only on more distinct
// inputs than it has coefficients, so that the rows confirm it rather than merely fix it.
template<typename ISolveLinear, typename IWriteSum, typename IWriteTerm, typename IMakeDefinition>
struct integer_polynomial_synthesizer {
    integer_polynomial_synthesizer(ISolveLinear& solve_linear, IWriteSum& write_sum, IWriteTerm& write_term,
                                   IMakeDefinition& make_definition, const type* integer_type,
                                   std::shared_ptr<const function_definition> multiply,
                                   size_t max_degree = k_integer_default_max_degree);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ISolveLinear& solve_linear_;
    IWriteSum& write_sum_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    std::shared_ptr<const function_definition> multiply_;
    size_t max_degree_;
};

#define INTEGER_POLYNOMIAL_SYNTHESIZER_TEMPLATE                                                                     \
    template<typename ISolveLinear, typename IWriteSum, typename IWriteTerm, typename IMakeDefinition>
#define INTEGER_POLYNOMIAL_SYNTHESIZER                                                                              \
    integer_polynomial_synthesizer<ISolveLinear, IWriteSum, IWriteTerm, IMakeDefinition>

INTEGER_POLYNOMIAL_SYNTHESIZER_TEMPLATE
INTEGER_POLYNOMIAL_SYNTHESIZER::integer_polynomial_synthesizer(ISolveLinear& solve_linear, IWriteSum& write_sum,
                                                               IWriteTerm& write_term,
                                                               IMakeDefinition& make_definition,
                                                               const type* integer_type,
                                                               std::shared_ptr<const function_definition> multiply,
                                                               size_t max_degree)
    : solve_linear_(solve_linear)
    , write_sum_(write_sum)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , multiply_(std::move(multiply))
    , max_degree_(max_degree) {}

INTEGER_POLYNOMIAL_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> INTEGER_POLYNOMIAL_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    using rational = typename ISolveLinear::rational;
    if (signature.return_type != integer_type_) return nullptr;
    for (size_t degree = 2; degree <= max_degree_; ++degree) {
        for (size_t column = 0; column < signature.parameter_types.size(); ++column) {
            if (signature.parameter_types[column] != integer_type_) continue;
            std::set<integer> distinct;
            std::vector<std::vector<rational>> equations;
            for (const example& row : rows) {
                const integer& input = std::any_cast<const integer&>(row.inputs[column]);
                distinct.insert(input);
                std::vector<rational> equation;
                integer power = 1;
                for (size_t exponent = 0; exponent <= degree; ++exponent, power *= input)
                    equation.push_back(rational(power));
                equation.push_back(rational(std::any_cast<const integer&>(row.output)));
                equations.push_back(std::move(equation));
            }
            if (distinct.size() < degree + 2) continue;
            const std::optional<std::vector<rational>> solution = solve_linear_.solve_linear(std::move(equations));
            if (!solution.has_value() || solution.value()[degree] == 0) continue;
            bool integral = true;
            for (const rational& coefficient : solution.value())
                integral = integral && denominator(coefficient) == 1;
            if (!integral) continue;
            std::vector<std::pair<integer, term>> summands;
            term power{.content = term::param{.index = column}};
            for (size_t exponent = 1; exponent <= degree; ++exponent) {
                summands.emplace_back(numerator(solution.value()[exponent]), power);
                power = term{.content = term::call{
                                 .definition = multiply_,
                                 .children = {power, term{.content = term::param{.index = column}}}}};
            }
            return make_definition_.make_definition(
                "polynomial",
                write_term_.write_term(signature.parameter_types,
                                       write_sum_.write_sum(std::move(summands), numerator(solution.value()[0]))));
        }
    }
    return nullptr;
}

#undef INTEGER_POLYNOMIAL_SYNTHESIZER_TEMPLATE
#undef INTEGER_POLYNOMIAL_SYNTHESIZER

#endif
