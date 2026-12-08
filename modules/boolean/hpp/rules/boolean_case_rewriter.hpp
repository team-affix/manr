#ifndef BOOLEAN_CASE_REWRITER_HPP
#define BOOLEAN_CASE_REWRITER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/term.hpp"
#include "value_objects/traced_cut.hpp"
#include "value_objects/type.hpp"

// Rewrites a `case` with one key as an `if` with its arms' bodies in place: case(c, true, f, g, x…) becomes
// if(c, f's body, g's body), and a key of another type k is tested by that type's equality, if(equal(s, k), …). It
// holds on every input, so the one rule passes it on any rows. The arms must take the cut's params in order, so that
// their bodies read the same params. An arm that is itself a case is left until it is compressed: an `if` runs both
// sides on every row, so the arms would no longer see their own rows alone.
template<typename IReadTerm, typename IWriteTerm, typename IMakeDefinition>
struct boolean_case_rewriter {
    boolean_case_rewriter(IReadTerm& read_term, IWriteTerm& write_term, IMakeDefinition& make_definition,
                          const type* boolean_type, std::vector<std::shared_ptr<const function_definition>> choices,
                          std::vector<std::shared_ptr<const function_definition>> equals);
    std::vector<std::shared_ptr<const function_definition>> rewrite_cut(const traced_cut& traced) const;
private:
    static bool holds_case(const expression& body);

    IReadTerm& read_term_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* boolean_type_;
    std::vector<std::shared_ptr<const function_definition>> choices_;
    std::vector<std::shared_ptr<const function_definition>> equals_;
};

#define BOOLEAN_CASE_REWRITER_TEMPLATE template<typename IReadTerm, typename IWriteTerm, typename IMakeDefinition>
#define BOOLEAN_CASE_REWRITER boolean_case_rewriter<IReadTerm, IWriteTerm, IMakeDefinition>

BOOLEAN_CASE_REWRITER_TEMPLATE
BOOLEAN_CASE_REWRITER::boolean_case_rewriter(IReadTerm& read_term, IWriteTerm& write_term,
                                             IMakeDefinition& make_definition, const type* boolean_type,
                                             std::vector<std::shared_ptr<const function_definition>> choices,
                                             std::vector<std::shared_ptr<const function_definition>> equals)
    : read_term_(read_term)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , boolean_type_(boolean_type)
    , choices_(std::move(choices))
    , equals_(std::move(equals)) {}

BOOLEAN_CASE_REWRITER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_CASE_REWRITER::rewrite_cut(
    const traced_cut& traced) const {
    std::vector<std::shared_ptr<const function_definition>> rewrites;
    if (!traced.cut.frontier.empty()) return rewrites;
    const expression& e = *traced.cut.expression;
    const node::call* call = std::get_if<node::call>(&e.nodes.at(traced.cut.root).content);
    const size_t parameter_count = traced.signature.parameter_types.size();
    if (call == nullptr || call->definition->name != "case" || call->children.size() != parameter_count + 4)
        return rewrites;
    const function_signature& case_signature =
        std::get<function_signature>(call->definition->function_type->content);
    const type* const key_type = case_signature.parameter_types.front();
    std::shared_ptr<const function_definition> equal;
    for (const std::shared_ptr<const function_definition>& candidate : equals_)
        if (std::get<function_signature>(candidate->function_type->content).parameter_types.front() == key_type)
            equal = candidate;
    if (key_type != boolean_type_ && equal == nullptr) return rewrites;
    for (size_t index = 0; index < parameter_count; ++index) {
        const node::param* argument = std::get_if<node::param>(&e.nodes.at(call->children[4 + index]).content);
        if (argument == nullptr || argument->index != index) return rewrites;
    }
    const node::call* key = std::get_if<node::call>(&e.nodes.at(call->children[1]).content);
    const node::reference* keyed = std::get_if<node::reference>(&e.nodes.at(call->children[2]).content);
    const node::reference* fallback = std::get_if<node::reference>(&e.nodes.at(call->children[3]).content);
    if (key == nullptr || !key->children.empty() || keyed == nullptr || fallback == nullptr) return rewrites;
    if (keyed->definition->expression == nullptr || fallback->definition->expression == nullptr) return rewrites;
    if (holds_case(*keyed->definition->expression) || holds_case(*fallback->definition->expression)) return rewrites;
    std::shared_ptr<const function_definition> choice;
    for (const std::shared_ptr<const function_definition>& candidate : choices_)
        if (std::get<function_signature>(candidate->function_type->content).return_type ==
            traced.signature.return_type)
            choice = candidate;
    if (choice == nullptr) return rewrites;
    bool key_is_true = true;
    if (key_type == boolean_type_) {
        record scratch{.output = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = 1;
        key_is_true = std::any_cast<bool>(key->definition->callable(scratch, remaining_steps, nullptr));
    }
    term taken = read_term_.read_term(*keyed->definition->expression);
    term other = read_term_.read_term(*fallback->definition->expression);
    const node_id subject = call->children.front();
    term condition = read_term_.read_term(expression{.parameter_types = e.parameter_types,
                                                     .root = subject,
                                                     .nodes = e.nodes});
    if (key_type != boolean_type_)
        condition = term{.content = term::call{
                             .definition = equal,
                             .children = {std::move(condition),
                                          term{.content = term::call{.definition = key->definition, .children = {}}}}}};
    const term built{.content = term::call{
                         .definition = choice,
                         .children = {std::move(condition), key_is_true ? std::move(taken) : std::move(other),
                                      key_is_true ? std::move(other) : std::move(taken)}}};
    rewrites.push_back(
        make_definition_.make_definition("chosen", write_term_.write_term(traced.signature.parameter_types, built)));
    return rewrites;
}

// Whether a body is a case at its root.
BOOLEAN_CASE_REWRITER_TEMPLATE
bool BOOLEAN_CASE_REWRITER::holds_case(const expression& body) {
    const node::call* call = std::get_if<node::call>(&body.nodes.at(body.root).content);
    return call != nullptr && call->definition->name == "case";
}

#undef BOOLEAN_CASE_REWRITER_TEMPLATE
#undef BOOLEAN_CASE_REWRITER

#endif
