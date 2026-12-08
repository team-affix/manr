#ifndef INTEGER_AFFINE_SYNTHESIZER_HPP
#define INTEGER_AFFINE_SYNTHESIZER_HPP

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

// Proposes c0 + c1·x1 + … + cn·xn over the integer inputs, with integer coefficients found exactly from the rows. An
// underdetermined system leaves its free coefficients 0.
template<typename ISolveLinear, typename IWriteSum, typename IWriteTerm, typename IMakeDefinition>
struct integer_affine_synthesizer {
    integer_affine_synthesizer(ISolveLinear& solve_linear, IWriteSum& write_sum, IWriteTerm& write_term,
                               IMakeDefinition& make_definition, const type* integer_type);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ISolveLinear& solve_linear_;
    IWriteSum& write_sum_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
};

#define INTEGER_AFFINE_SYNTHESIZER_TEMPLATE                                                                         \
    template<typename ISolveLinear, typename IWriteSum, typename IWriteTerm, typename IMakeDefinition>
#define INTEGER_AFFINE_SYNTHESIZER integer_affine_synthesizer<ISolveLinear, IWriteSum, IWriteTerm, IMakeDefinition>

INTEGER_AFFINE_SYNTHESIZER_TEMPLATE
INTEGER_AFFINE_SYNTHESIZER::integer_affine_synthesizer(ISolveLinear& solve_linear, IWriteSum& write_sum,
                                                       IWriteTerm& write_term, IMakeDefinition& make_definition,
                                                       const type* integer_type)
    : solve_linear_(solve_linear)
    , write_sum_(write_sum)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type) {}

INTEGER_AFFINE_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> INTEGER_AFFINE_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    using rational = typename ISolveLinear::rational;
    if (rows.empty() || signature.return_type != integer_type_) return nullptr;
    std::vector<size_t> columns;
    for (size_t index = 0; index < signature.parameter_types.size(); ++index)
        if (signature.parameter_types[index] == integer_type_) columns.push_back(index);
    std::vector<std::vector<rational>> equations;
    for (const example& row : rows) {
        std::vector<rational> equation{rational(1)};
        for (const size_t column : columns)
            equation.push_back(rational(std::any_cast<const integer&>(row.inputs[column])));
        equation.push_back(rational(std::any_cast<const integer&>(row.output)));
        equations.push_back(std::move(equation));
    }
    const std::optional<std::vector<rational>> solution = solve_linear_.solve_linear(std::move(equations));
    if (!solution.has_value()) return nullptr;
    for (const rational& coefficient : solution.value())
        if (denominator(coefficient) != 1) return nullptr;
    std::vector<std::pair<integer, term>> summands;
    for (size_t index = 0; index < columns.size(); ++index)
        summands.emplace_back(numerator(solution.value()[index + 1]),
                              term{.content = term::param{.index = columns[index]}});
    return make_definition_.make_definition(
        "affine", write_term_.write_term(signature.parameter_types,
                                         write_sum_.write_sum(std::move(summands), numerator(solution.value()[0]))));
}

#undef INTEGER_AFFINE_SYNTHESIZER_TEMPLATE
#undef INTEGER_AFFINE_SYNTHESIZER

#endif
