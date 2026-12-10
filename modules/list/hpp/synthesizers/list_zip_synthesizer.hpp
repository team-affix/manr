#ifndef LIST_ZIP_SYNTHESIZER_HPP
#define LIST_ZIP_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The largest list terms zipped, unless the caller says otherwise.
inline constexpr size_t k_list_default_max_zipped_size = 3;

// Proposes zip_with(f, xs, ys) for a list output, with xs and ys list terms over the inputs (an input, its tail, its
// reverse…: the smallest pairs first) whose shorter length every output has, and f the smallest enumerated term on
// the pairs of integers in the same place that gives the output's integer there: max(x, y) element by element, or the
// steps of a list as zip_with(subtract, tail(x), x). The function is its own context: its rows are the pairs.
template<typename IEnumerateTerms0, typename IEnumerateTerms1, typename IWriteTerm, typename IMakeDefinition>
struct list_zip_synthesizer {
    list_zip_synthesizer(IEnumerateTerms0& enumerate_sources, IEnumerateTerms1& enumerate_pairs,
                         IWriteTerm& write_term, IMakeDefinition& make_definition,
                         const type* integer_type, const type* list_type,
                         std::shared_ptr<const function_definition> zip_with,
                         size_t max_zipped_size = k_list_default_max_zipped_size);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    std::optional<term> find_function(const std::vector<example>& rows, const default_banked_term& left,
                                      const default_banked_term& right) const;

    IEnumerateTerms0& enumerate_sources_;
    IEnumerateTerms1& enumerate_pairs_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* list_type_;
    std::shared_ptr<const function_definition> zip_with_;
    size_t max_zipped_size_;
};

#define LIST_ZIP_SYNTHESIZER_TEMPLATE                                                                                  \
    template<typename IEnumerateTerms0, typename IEnumerateTerms1, typename IWriteTerm, typename IMakeDefinition>
#define LIST_ZIP_SYNTHESIZER                                                                                           \
    list_zip_synthesizer<IEnumerateTerms0, IEnumerateTerms1, IWriteTerm, IMakeDefinition>

LIST_ZIP_SYNTHESIZER_TEMPLATE
LIST_ZIP_SYNTHESIZER::list_zip_synthesizer(IEnumerateTerms0& enumerate_sources, IEnumerateTerms1& enumerate_pairs,
                                           IWriteTerm& write_term, IMakeDefinition& make_definition,
                                           const type* integer_type,
                                           const type* list_type, std::shared_ptr<const function_definition> zip_with,
                                           size_t max_zipped_size)
    : enumerate_sources_(enumerate_sources)
    , enumerate_pairs_(enumerate_pairs)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , list_type_(list_type)
    , zip_with_(std::move(zip_with))
    , max_zipped_size_(max_zipped_size) {}

LIST_ZIP_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_ZIP_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                            const std::vector<example>& rows) const {
    if (signature.return_type != list_type_ || rows.empty()) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    for (const example& row : rows)
        inputs.push_back(row.inputs);
    std::vector<const default_banked_term*> sources;
    const std::shared_ptr<const std::vector<default_banked_term>> source_bank =
        enumerate_sources_.enumerate_terms(signature.parameter_types, inputs);
    for (const default_banked_term& source : *source_bank)
        if (source.value_type == list_type_ && source.size <= max_zipped_size_) sources.push_back(&source);
    for (size_t total = 2; total <= 2 * max_zipped_size_; ++total) {
        for (const default_banked_term* const left : sources) {
            for (const default_banked_term* const right : sources) {
                if (left->size + right->size != total) continue;
                const std::optional<term> function = find_function(rows, *left, *right);
                if (!function.has_value()) continue;
                const term zipped{.content = term::call{.definition = zip_with_,
                                                        .children = {function.value(), left->built, right->built}}};
                return make_definition_.make_definition("zipped",
                                                        write_term_.write_term(signature.parameter_types, zipped));
            }
        }
    }
    return nullptr;
}

// A reference to the smallest function of two integers that gives every output's integers from the pairs in the same
// place, when every output is as long as the shorter list and equal pairs give equal integers; nothing otherwise.
LIST_ZIP_SYNTHESIZER_TEMPLATE
std::optional<term> LIST_ZIP_SYNTHESIZER::find_function(const std::vector<example>& rows,
                                                        const default_banked_term& left,
                                                        const default_banked_term& right) const {
    std::map<std::string, size_t> positions;
    std::vector<std::vector<std::any>> pairs;
    std::vector<integer> wanted;
    bool informative = false;
    for (size_t row = 0; row < rows.size(); ++row) {
        const integer_list& first = std::any_cast<const integer_list&>(left.values[row]);
        const integer_list& second = std::any_cast<const integer_list&>(right.values[row]);
        const integer_list& output = std::any_cast<const integer_list&>(rows[row].output);
        if (output.size() != std::min(first.size(), second.size())) return std::nullopt;
        informative = informative || !output.empty();
        for (size_t index = 0; index < output.size(); ++index) {
            const std::string key = first[index].str() + "," + second[index].str();
            const auto [found, inserted] = positions.emplace(key, pairs.size());
            if (!inserted) {
                if (wanted[found->second] != output[index]) return std::nullopt;
                continue;
            }
            pairs.push_back({std::any(first[index]), std::any(second[index])});
            wanted.push_back(output[index]);
        }
    }
    if (!informative) return std::nullopt;
    const std::shared_ptr<const std::vector<default_banked_term>> kept_bank =
        enumerate_pairs_.enumerate_terms({integer_type_, integer_type_}, pairs);
    for (const default_banked_term& kept : *kept_bank) {
        if (kept.value_type != integer_type_) continue;
        bool fits = true;
        for (size_t pair = 0; pair < pairs.size() && fits; ++pair)
            fits = std::any_cast<const integer&>(kept.values[pair]) == wanted[pair];
        if (!fits) continue;
        const std::shared_ptr<const function_definition> function = make_definition_.make_definition(
            "paired", write_term_.write_term({integer_type_, integer_type_}, kept.built));
        return term{.content = term::reference{.definition = function}};
    }
    return std::nullopt;
}

#undef LIST_ZIP_SYNTHESIZER_TEMPLATE
#undef LIST_ZIP_SYNTHESIZER

#endif
