#ifndef DEFAULT_LOOKUP_SYNTHESIZER_HPP
#define DEFAULT_LOOKUP_SYNTHESIZER_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <variant>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Proposes the piecewise function that reproduces the rows exactly, the fallback every search starts from. It splits
// the rows on the input with the fewest distinct values into a lazy `case` whose arms are helpers over the same
// arguments, each built the same way from only its own rows, down to a constant. The largest group is the default.
// Because each arm is its own context, a cut inside an arm sees only that arm's rows: a later replacement there needs
// to agree with that subset alone.
template<typename IPrintValue, typename IMakeLiteral, typename IMakeCase, typename IMakeName, typename IWriteTerm,
         typename IMakeDefinition>
struct default_lookup_synthesizer {
    default_lookup_synthesizer(IPrintValue& print_value, IMakeLiteral& make_literal, IMakeCase& make_case,
                       IMakeName& make_name, IWriteTerm& write_term, IMakeDefinition& make_definition);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    struct group {
        std::string key;
        std::vector<example> rows;
    };

    term build_term(const function_signature& signature, const std::vector<example>& rows) const;

    IPrintValue& print_value_;
    IMakeLiteral& make_literal_;
    IMakeCase& make_case_;
    IMakeName& make_name_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
};

#define DEFAULT_LOOKUP_SYNTHESIZER_TEMPLATE                                                                            \
    template<typename IPrintValue, typename IMakeLiteral, typename IMakeCase, typename IMakeName,                      \
             typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_LOOKUP_SYNTHESIZER                                                                                     \
    default_lookup_synthesizer<IPrintValue, IMakeLiteral, IMakeCase, IMakeName, IWriteTerm, IMakeDefinition>

DEFAULT_LOOKUP_SYNTHESIZER_TEMPLATE
DEFAULT_LOOKUP_SYNTHESIZER::default_lookup_synthesizer(IPrintValue& print_value, IMakeLiteral& make_literal,
                                                       IMakeCase& make_case,
                                       IMakeName& make_name, IWriteTerm& write_term, IMakeDefinition& make_definition)
    : print_value_(print_value)
    , make_literal_(make_literal)
    , make_case_(make_case)
    , make_name_(make_name)
    , write_term_(write_term)
    , make_definition_(make_definition) {}

DEFAULT_LOOKUP_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_LOOKUP_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                          const std::vector<example>& rows) const {
    const bool comparable = std::holds_alternative<std::type_index>(signature.return_type->content);
    if (rows.empty() || !comparable) return nullptr;
    return make_definition_.make_definition("lookup",
                                            write_term_.write_term(signature.parameter_types,
                                                                   build_term(signature, rows)));
}

// The term for some rows: a constant if they all give one output, otherwise a `case` on the input that splits them
// into the fewest groups.
DEFAULT_LOOKUP_SYNTHESIZER_TEMPLATE
term DEFAULT_LOOKUP_SYNTHESIZER::build_term(const function_signature& signature,
                                            const std::vector<example>& rows) const {
    const term constant{.content = term::call{
        .definition = make_literal_.make_literal(signature.return_type, rows.front().output), .children = {}}};
    const std::string first_output = print_value_.print_value(signature.return_type, rows.front().output);
    bool one_output = true;
    for (const example& row : rows)
        one_output = one_output && print_value_.print_value(signature.return_type, row.output) == first_output;
    if (one_output) return constant;
    std::vector<group> groups;
    size_t column = signature.parameter_types.size();
    for (size_t index = 0; index < signature.parameter_types.size(); ++index) {
        const type* const key_type = signature.parameter_types[index];
        if (!std::holds_alternative<std::type_index>(key_type->content)) continue;
        std::vector<group> split;
        for (const example& row : rows) {
            const std::string key = print_value_.print_value(key_type, row.inputs[index]);
            size_t found = 0;
            while (found < split.size() && split[found].key != key)
                ++found;
            if (found == split.size()) split.push_back(group{.key = key, .rows = {}});
            split[found].rows.push_back(row);
        }
        const bool splits = split.size() > 1;
        const bool fewer = column == signature.parameter_types.size() || split.size() < groups.size();
        if (!splits || !fewer) continue;
        column = index;
        groups = std::move(split);
    }
    if (column == signature.parameter_types.size()) return constant;
    size_t largest = 0;
    for (size_t index = 1; index < groups.size(); ++index)
        if (groups[index].rows.size() > groups[largest].rows.size()) largest = index;
    const type* const key_type = signature.parameter_types[column];
    std::vector<term> children{term{.content = term::param{.index = column}}};
    std::shared_ptr<const function_definition> default_arm;
    for (size_t index = 0; index < groups.size(); ++index) {
        const std::shared_ptr<const function_definition> arm = make_definition_.make_definition(
            make_name_.make_name(),
            write_term_.write_term(signature.parameter_types, build_term(signature, groups[index].rows)));
        if (index == largest) {
            default_arm = arm;
            continue;
        }
        const example& first = groups[index].rows.front();
        children.push_back(term{.content = term::call{
                                    .definition = make_literal_.make_literal(key_type, first.inputs[column]),
                                    .children = {}}});
        children.push_back(term{.content = term::reference{.definition = arm}});
    }
    children.push_back(term{.content = term::reference{.definition = default_arm}});
    for (size_t index = 0; index < signature.parameter_types.size(); ++index)
        children.push_back(term{.content = term::param{.index = index}});
    return term{.content = term::call{.definition = make_case_.make_case(key_type, groups.size() - 1, signature),
                                      .children = std::move(children)}};
}

#undef DEFAULT_LOOKUP_SYNTHESIZER_TEMPLATE
#undef DEFAULT_LOOKUP_SYNTHESIZER

#endif
