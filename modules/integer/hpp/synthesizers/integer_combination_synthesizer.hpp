#ifndef INTEGER_COMBINATION_SYNTHESIZER_HPP
#define INTEGER_COMBINATION_SYNTHESIZER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The most enumerated terms combined at once, and how many of the smallest are tried in combinations of two or
// more (a single term is tried from the whole bank), unless the caller says otherwise.
inline constexpr size_t k_integer_default_max_combined = 3;
inline constexpr size_t k_integer_default_max_features = 40;

// Proposes c0 + c1·f1 + … + ck·fk with integer coefficients, each fi an enumerated integer term over the inputs (a
// feature): max(a, b) gives 2·max(a, b) + 1, and a·a, b·b and a·b give a² + b² + ab. The coefficients are solved
// exactly on a few rows and checked on all of them. The smallest combination is proposed. k features are combined
// only over at least k + 2 rows, so that the rows confirm the coefficients rather than merely fix them.
template<typename IEnumerateTerms, typename ISolveLinear, typename IWriteSum, typename IWriteTerm,
         typename IMakeDefinition>
struct integer_combination_synthesizer {
    integer_combination_synthesizer(IEnumerateTerms& enumerate_terms, ISolveLinear& solve_linear,
                                    IWriteSum& write_sum, IWriteTerm& write_term, IMakeDefinition& make_definition,
                                    const type* integer_type, size_t max_combined = k_integer_default_max_combined,
                                    size_t max_features = k_integer_default_max_features);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    struct feature {
        const default_banked_term* kept;
        std::vector<integer> values;
    };
    struct combination {
        std::vector<size_t> chosen;
        std::vector<integer> coefficients;
        size_t size;
    };

    void choose_features(const std::vector<feature>& features, const std::vector<integer>& outputs, size_t first,
                         size_t limit, size_t count, std::vector<size_t>& chosen,
                         std::optional<combination>& best) const;
    std::optional<std::vector<integer>> solve_coefficients(const std::vector<feature>& features,
                                                           const std::vector<size_t>& chosen,
                                                           const std::vector<integer>& outputs) const;

    IEnumerateTerms& enumerate_terms_;
    ISolveLinear& solve_linear_;
    IWriteSum& write_sum_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    size_t max_combined_;
    size_t max_features_;
};

#define INTEGER_COMBINATION_SYNTHESIZER_TEMPLATE                                                                       \
    template<typename IEnumerateTerms, typename ISolveLinear, typename IWriteSum, typename IWriteTerm,                 \
             typename IMakeDefinition>
#define INTEGER_COMBINATION_SYNTHESIZER                                                                                \
    integer_combination_synthesizer<IEnumerateTerms, ISolveLinear, IWriteSum, IWriteTerm, IMakeDefinition>

INTEGER_COMBINATION_SYNTHESIZER_TEMPLATE
INTEGER_COMBINATION_SYNTHESIZER::integer_combination_synthesizer(IEnumerateTerms& enumerate_terms,
                                                                 ISolveLinear& solve_linear, IWriteSum& write_sum,
                                                                 IWriteTerm& write_term,
                                                                 IMakeDefinition& make_definition,
                                                                 const type* integer_type, size_t max_combined,
                                                                 size_t max_features)
    : enumerate_terms_(enumerate_terms)
    , solve_linear_(solve_linear)
    , write_sum_(write_sum)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , max_combined_(max_combined)
    , max_features_(max_features) {}

INTEGER_COMBINATION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> INTEGER_COMBINATION_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    if (rows.empty() || signature.return_type != integer_type_) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    std::vector<integer> outputs;
    for (const example& row : rows) {
        inputs.push_back(row.inputs);
        outputs.push_back(std::any_cast<const integer&>(row.output));
    }
    std::vector<feature> features;
    const std::shared_ptr<const std::vector<default_banked_term>> banked =
        enumerate_terms_.enumerate_terms(signature.parameter_types, inputs);
    const std::vector<default_banked_term>& bank = *banked;
    for (const default_banked_term& kept : bank) {
        if (kept.value_type != integer_type_) continue;
        std::vector<integer> values;
        for (const std::any& value : kept.values)
            values.push_back(std::any_cast<const integer&>(value));
        bool varies = false;
        for (const integer& value : values)
            varies = varies || value != values.front();
        if (varies) features.push_back(feature{.kept = &kept, .values = std::move(values)});
    }
    std::optional<combination> best;
    for (size_t count = 1; count <= max_combined_ && count <= features.size() && count + 2 <= rows.size(); ++count) {
        const bool smaller_possible = !best.has_value() || 2 * count - 1 < best.value().size;
        if (!smaller_possible) break;
        const size_t limit = count == 1 ? features.size() : std::min(features.size(), max_features_);
        std::vector<size_t> chosen;
        choose_features(features, outputs, 0, limit, count, chosen, best);
    }
    if (!best.has_value()) return nullptr;
    std::vector<std::pair<integer, term>> summands;
    for (size_t index = 0; index < best.value().chosen.size(); ++index)
        summands.emplace_back(best.value().coefficients[index + 1],
                              features[best.value().chosen[index]].kept->built);
    return make_definition_.make_definition(
        "combination",
        write_term_.write_term(signature.parameter_types,
                               write_sum_.write_sum(std::move(summands), best.value().coefficients.front())));
}

// Chooses `count` features from `first` up to `limit`, in order, and keeps the combination of the chosen ones if it
// gives the outputs and is smaller than the best so far. A combination's size is its features' sizes, one node per
// sum, two per coefficient other than ±1 and two for a constant other than 0.
INTEGER_COMBINATION_SYNTHESIZER_TEMPLATE
void INTEGER_COMBINATION_SYNTHESIZER::choose_features(const std::vector<feature>& features,
                                                      const std::vector<integer>& outputs, size_t first, size_t limit,
                                                      size_t count, std::vector<size_t>& chosen,
                                                      std::optional<combination>& best) const {
    if (chosen.size() == count) {
        size_t size = count - 1;
        for (const size_t index : chosen)
            size += features[index].kept->size;
        if (best.has_value() && size >= best.value().size) return;
        const std::optional<std::vector<integer>> coefficients = solve_coefficients(features, chosen, outputs);
        if (!coefficients.has_value()) return;
        for (size_t index = 1; index < coefficients.value().size(); ++index) {
            if (coefficients.value()[index] == 0) return;
            const bool unit = coefficients.value()[index] == 1 || coefficients.value()[index] == -1;
            size += unit ? 0 : 2;
        }
        size += coefficients.value().front() == 0 ? 0 : 2;
        if (best.has_value() && size >= best.value().size) return;
        best = combination{.chosen = chosen, .coefficients = coefficients.value(), .size = size};
        return;
    }
    for (size_t index = first; index + (count - chosen.size()) <= limit; ++index) {
        chosen.push_back(index);
        choose_features(features, outputs, index + 1, limit, count, chosen, best);
        chosen.pop_back();
    }
}

// Solves for the constant and the chosen features' coefficients on a few rows spread over the data, exactly, then
// checks them on every row. Nothing if they are not integers or do not give every output.
INTEGER_COMBINATION_SYNTHESIZER_TEMPLATE
std::optional<std::vector<integer>> INTEGER_COMBINATION_SYNTHESIZER::solve_coefficients(
    const std::vector<feature>& features, const std::vector<size_t>& chosen,
    const std::vector<integer>& outputs) const {
    using rational = typename ISolveLinear::rational;
    const size_t sampled = std::min(outputs.size(), chosen.size() + 6);
    std::vector<std::vector<rational>> equations;
    for (size_t sample = 0; sample < sampled; ++sample) {
        const size_t row = sample * outputs.size() / sampled;
        std::vector<rational> equation{rational(1)};
        for (const size_t index : chosen)
            equation.push_back(rational(features[index].values[row]));
        equation.push_back(rational(outputs[row]));
        equations.push_back(std::move(equation));
    }
    const std::optional<std::vector<rational>> solution = solve_linear_.solve_linear(std::move(equations));
    if (!solution.has_value()) return std::nullopt;
    std::vector<integer> coefficients;
    for (const rational& coefficient : solution.value()) {
        if (denominator(coefficient) != 1) return std::nullopt;
        coefficients.push_back(numerator(coefficient));
    }
    for (size_t row = 0; row < outputs.size(); ++row) {
        integer value = coefficients.front();
        for (size_t index = 0; index < chosen.size(); ++index)
            value += coefficients[index + 1] * features[chosen[index]].values[row];
        if (value != outputs[row]) return std::nullopt;
    }
    return coefficients;
}

#undef INTEGER_COMBINATION_SYNTHESIZER_TEMPLATE
#undef INTEGER_COMBINATION_SYNTHESIZER

#endif
