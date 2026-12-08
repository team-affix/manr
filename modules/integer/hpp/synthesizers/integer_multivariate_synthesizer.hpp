#ifndef INTEGER_MULTIVARIATE_SYNTHESIZER_HPP
#define INTEGER_MULTIVARIATE_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The highest total degree tried, unless the caller says otherwise.
inline constexpr size_t k_integer_default_max_total_degree = 3;

// Proposes a polynomial of degree 2 or more in two or more integer inputs, a sum of monomials such as
// x·y·z + x² − 2y + 3, with integer coefficients found exactly from the rows: the lowest total degree first. Every
// monomial up to that degree is an unknown, and a degree is tried only on more rows than it has unknowns, so that the
// rows confirm it rather than merely fix it.
template<typename ISolveLinear, typename IWriteSum, typename IWriteTerm, typename IMakeDefinition>
struct integer_multivariate_synthesizer {
    integer_multivariate_synthesizer(ISolveLinear& solve_linear, IWriteSum& write_sum, IWriteTerm& write_term,
                                     IMakeDefinition& make_definition, const type* integer_type,
                                     std::shared_ptr<const function_definition> multiply,
                                     size_t max_total_degree = k_integer_default_max_total_degree);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using exponents_t = std::vector<size_t>;

    void list_monomials(size_t column, size_t remaining, exponents_t& exponents,
                        std::vector<exponents_t>& monomials) const;

    ISolveLinear& solve_linear_;
    IWriteSum& write_sum_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    std::shared_ptr<const function_definition> multiply_;
    size_t max_total_degree_;
};

#define INTEGER_MULTIVARIATE_SYNTHESIZER_TEMPLATE                                                                   \
    template<typename ISolveLinear, typename IWriteSum, typename IWriteTerm, typename IMakeDefinition>
#define INTEGER_MULTIVARIATE_SYNTHESIZER                                                                            \
    integer_multivariate_synthesizer<ISolveLinear, IWriteSum, IWriteTerm, IMakeDefinition>

INTEGER_MULTIVARIATE_SYNTHESIZER_TEMPLATE
INTEGER_MULTIVARIATE_SYNTHESIZER::integer_multivariate_synthesizer(ISolveLinear& solve_linear, IWriteSum& write_sum,
                                                                   IWriteTerm& write_term,
                                                                   IMakeDefinition& make_definition,
                                                                   const type* integer_type,
                                                                   std::shared_ptr<const function_definition> multiply,
                                                                   size_t max_total_degree)
    : solve_linear_(solve_linear)
    , write_sum_(write_sum)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , multiply_(std::move(multiply))
    , max_total_degree_(max_total_degree) {}

INTEGER_MULTIVARIATE_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> INTEGER_MULTIVARIATE_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    using rational = typename ISolveLinear::rational;
    if (signature.return_type != integer_type_) return nullptr;
    std::vector<size_t> columns;
    for (size_t column = 0; column < signature.parameter_types.size(); ++column)
        if (signature.parameter_types[column] == integer_type_) columns.push_back(column);
    if (columns.size() < 2) return nullptr;
    for (size_t degree = 2; degree <= max_total_degree_; ++degree) {
        std::vector<exponents_t> monomials;
        exponents_t exponents(columns.size(), 0);
        list_monomials(0, degree, exponents, monomials);
        if (rows.size() < monomials.size() + 2) return nullptr;
        std::vector<std::vector<integer>> values;
        std::vector<std::vector<rational>> equations;
        for (const example& row : rows) {
            std::vector<integer> row_values;
            std::vector<rational> equation;
            for (const exponents_t& monomial : monomials) {
                integer value = 1;
                for (size_t index = 0; index < columns.size(); ++index)
                    for (size_t power = 0; power < monomial[index]; ++power)
                        value *= std::any_cast<const integer&>(row.inputs[columns[index]]);
                row_values.push_back(value);
                equation.push_back(rational(value));
            }
            equation.push_back(rational(std::any_cast<const integer&>(row.output)));
            values.push_back(std::move(row_values));
            equations.push_back(std::move(equation));
        }
        const std::optional<std::vector<rational>> solution = solve_linear_.solve_linear(std::move(equations));
        if (!solution.has_value()) continue;
        bool integral = true;
        bool reaches_degree = false;
        for (size_t index = 0; index < monomials.size(); ++index) {
            integral = integral && denominator(solution.value()[index]) == 1;
            size_t total = 0;
            for (const size_t power : monomials[index])
                total += power;
            reaches_degree = reaches_degree || (total == degree && solution.value()[index] != 0);
        }
        if (!integral || !reaches_degree) continue;
        integer constant = 0;
        std::vector<std::pair<integer, term>> summands;
        for (size_t index = 0; index < monomials.size(); ++index) {
            const integer coefficient = numerator(solution.value()[index]);
            if (coefficient == 0) continue;
            std::optional<term> product;
            for (size_t column = 0; column < columns.size(); ++column) {
                for (size_t power = 0; power < monomials[index][column]; ++power) {
                    term factor{.content = term::param{.index = columns[column]}};
                    if (!product.has_value()) {
                        product = std::move(factor);
                        continue;
                    }
                    product = term{.content = term::call{.definition = multiply_,
                                                         .children = {std::move(product.value()), std::move(factor)}}};
                }
            }
            if (!product.has_value()) {
                constant = coefficient;
                continue;
            }
            summands.emplace_back(coefficient, std::move(product.value()));
        }
        return make_definition_.make_definition(
            "multivariate",
            write_term_.write_term(signature.parameter_types, write_sum_.write_sum(std::move(summands), constant)));
    }
    return nullptr;
}

// Lists every monomial of total degree at most `remaining` over the columns from `column` on, the constant first.
INTEGER_MULTIVARIATE_SYNTHESIZER_TEMPLATE
void INTEGER_MULTIVARIATE_SYNTHESIZER::list_monomials(size_t column, size_t remaining, exponents_t& exponents,
                                                      std::vector<exponents_t>& monomials) const {
    if (column == exponents.size()) {
        monomials.push_back(exponents);
        return;
    }
    for (size_t power = 0; power <= remaining; ++power) {
        exponents[column] = power;
        list_monomials(column + 1, remaining - power, exponents, monomials);
    }
    exponents[column] = 0;
}

#undef INTEGER_MULTIVARIATE_SYNTHESIZER_TEMPLATE
#undef INTEGER_MULTIVARIATE_SYNTHESIZER

#endif
