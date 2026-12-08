#ifndef LIST_FILTER_SYNTHESIZER_HPP
#define LIST_FILTER_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The steps one test of an element may take, unless the caller says otherwise.
inline constexpr size_t k_list_default_steps_per_test = 1000;

// Proposes filter(p, xs) for a list input xs of which every output list keeps some elements in order: the cut drawn
// at the test of each element. Its rows are the elements, each with whether the output keeps it, read by matching the
// output against the input from the left; an element seen kept once and dropped once gives no filter. The test is the
// smallest candidate the collector proposes on those rows, or else their table, a lookup the case laws then reduce,
// and is kept only when filtering every row's list by it gives the row's output.
template<typename ICollectCandidates, typename ISynthesizeLookup, typename IWriteTerm, typename IMakeDefinition>
struct list_filter_synthesizer {
    list_filter_synthesizer(ICollectCandidates& collect_candidates, ISynthesizeLookup& synthesize_lookup,
                            IWriteTerm& write_term, IMakeDefinition& make_definition, const type* integer_type,
                            const type* boolean_type, const type* list_type,
                            std::shared_ptr<const function_definition> filter,
                            size_t steps_per_test = k_list_default_steps_per_test);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;

    std::optional<std::vector<example>> read_tests(size_t column, const std::vector<example>& rows) const;
    bool filter_rows(const function_definition& test, size_t column, const std::vector<example>& rows) const;
    static size_t size_of(const definition_t& definition);

    ICollectCandidates& collect_candidates_;
    ISynthesizeLookup& synthesize_lookup_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* boolean_type_;
    const type* list_type_;
    definition_t filter_;
    size_t steps_per_test_;
};

#define LIST_FILTER_SYNTHESIZER_TEMPLATE                                                                            \
    template<typename ICollectCandidates, typename ISynthesizeLookup, typename IWriteTerm, typename IMakeDefinition>
#define LIST_FILTER_SYNTHESIZER                                                                                     \
    list_filter_synthesizer<ICollectCandidates, ISynthesizeLookup, IWriteTerm, IMakeDefinition>

LIST_FILTER_SYNTHESIZER_TEMPLATE
LIST_FILTER_SYNTHESIZER::list_filter_synthesizer(ICollectCandidates& collect_candidates,
                                                 ISynthesizeLookup& synthesize_lookup, IWriteTerm& write_term,
                                                 IMakeDefinition& make_definition, const type* integer_type,
                                                 const type* boolean_type, const type* list_type,
                                                 definition_t filter, size_t steps_per_test)
    : collect_candidates_(collect_candidates)
    , synthesize_lookup_(synthesize_lookup)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , boolean_type_(boolean_type)
    , list_type_(list_type)
    , filter_(std::move(filter))
    , steps_per_test_(steps_per_test) {}

LIST_FILTER_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_FILTER_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                               const std::vector<example>& rows) const {
    if (signature.return_type != list_type_) return nullptr;
    const function_signature test_signature{.parameter_types = {integer_type_}, .return_type = boolean_type_};
    for (size_t column = 0; column < signature.parameter_types.size(); ++column) {
        if (signature.parameter_types[column] != list_type_) continue;
        const std::optional<std::vector<example>> tests = read_tests(column, rows);
        if (!tests.has_value() || tests.value().empty()) continue;
        definition_t smallest;
        for (const definition_t& candidate : collect_candidates_.collect_candidates(test_signature, tests.value())) {
            const bool smaller = smallest == nullptr || size_of(candidate) < size_of(smallest);
            if (smaller && filter_rows(*candidate, column, rows)) smallest = candidate;
        }
        if (smallest == nullptr) {
            const definition_t table = synthesize_lookup_.synthesize(test_signature, tests.value());
            if (table != nullptr && filter_rows(*table, column, rows)) smallest = table;
        }
        if (smallest == nullptr) continue;
        const term filtered{.content = term::call{
                                .definition = filter_,
                                .children = {term{.content = term::reference{.definition = smallest}},
                                             term{.content = term::param{.index = column}}}}};
        return make_definition_.make_definition("filtered",
                                                write_term_.write_term(signature.parameter_types, filtered));
    }
    return nullptr;
}

// One row per distinct element of the column's lists, with whether the output keeps it; nothing when an output is
// not the input with some elements dropped, or an element is kept once and dropped once.
LIST_FILTER_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> LIST_FILTER_SYNTHESIZER::read_tests(size_t column,
                                                                        const std::vector<example>& rows) const {
    std::map<integer, bool> kept;
    for (const example& row : rows) {
        const integer_list& input = std::any_cast<const integer_list&>(row.inputs[column]);
        const integer_list& output = std::any_cast<const integer_list&>(row.output);
        size_t matched = 0;
        for (const integer& element : input) {
            const bool keeps = matched < output.size() && output[matched] == element;
            if (keeps) ++matched;
            const auto [found, inserted] = kept.emplace(element, keeps);
            if (!inserted && found->second != keeps) return std::nullopt;
        }
        if (matched != output.size()) return std::nullopt;
    }
    std::vector<example> tests;
    for (const auto& [element, keeps] : kept)
        tests.push_back(example{.inputs = {std::any(element)}, .output = std::any(keeps)});
    return tests;
}

// Whether keeping the elements of the column's list that pass the test gives every row's output.
LIST_FILTER_SYNTHESIZER_TEMPLATE
bool LIST_FILTER_SYNTHESIZER::filter_rows(const function_definition& test, size_t column,
                                          const std::vector<example>& rows) const {
    for (const example& row : rows) {
        integer_list filtered;
        for (const integer& element : std::any_cast<const integer_list&>(row.inputs[column])) {
            const std::any arguments[] = {std::any(element)};
            record scratch{.output = {}, .steps = 0, .evaluations = {}};
            size_t remaining_steps = steps_per_test_;
            bool keeps = false;
            try {
                keeps = std::any_cast<bool>(test.callable(scratch, remaining_steps, arguments));
            } catch (const evaluation_failure&) {
                return false;
            }
            if (keeps) filtered.push_back(element);
        }
        if (filtered != std::any_cast<const integer_list&>(row.output)) return false;
    }
    return true;
}

LIST_FILTER_SYNTHESIZER_TEMPLATE
size_t LIST_FILTER_SYNTHESIZER::size_of(const definition_t& definition) {
    return definition->expression == nullptr ? 1 : definition->expression->nodes.size();
}

#undef LIST_FILTER_SYNTHESIZER_TEMPLATE
#undef LIST_FILTER_SYNTHESIZER

#endif
