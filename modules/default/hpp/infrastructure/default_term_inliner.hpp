#ifndef DEFAULT_TERM_INLINER_HPP
#define DEFAULT_TERM_INLINER_HPP

#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/term.hpp"

// Writes a call of a definition on argument terms as a term, inlined: a definition with syntax gives its body's term
// with each param replaced by its argument, so the call leaves no helper behind; a primitive gives the call itself.
template<typename IReadTerm>
struct default_term_inliner {
    default_term_inliner(IReadTerm& read_term);
    term inline_call(const std::shared_ptr<const function_definition>& called, std::vector<term> arguments) const;
private:
    static term substitute_params(const term& substituted, const std::vector<term>& arguments);

    IReadTerm& read_term_;
};

#define DEFAULT_TERM_INLINER_TEMPLATE template<typename IReadTerm>
#define DEFAULT_TERM_INLINER default_term_inliner<IReadTerm>

DEFAULT_TERM_INLINER_TEMPLATE
DEFAULT_TERM_INLINER::default_term_inliner(IReadTerm& read_term)
    : read_term_(read_term) {}

DEFAULT_TERM_INLINER_TEMPLATE
term DEFAULT_TERM_INLINER::inline_call(const std::shared_ptr<const function_definition>& called,
                               std::vector<term> arguments) const {
    if (called->expression == nullptr)
        return term{.content = term::call{.definition = called, .children = std::move(arguments)}};
    return substitute_params(read_term_.read_term(*called->expression), arguments);
}

DEFAULT_TERM_INLINER_TEMPLATE
term DEFAULT_TERM_INLINER::substitute_params(const term& substituted, const std::vector<term>& arguments) {
    if (const term::param* param = std::get_if<term::param>(&substituted.content)) return arguments[param->index];
    const term::call* call = std::get_if<term::call>(&substituted.content);
    if (call == nullptr) return substituted;
    std::vector<term> children;
    for (const term& child : call->children)
        children.push_back(substitute_params(child, arguments));
    return term{.content = term::call{.definition = call->definition, .children = std::move(children)}};
}

#undef DEFAULT_TERM_INLINER_TEMPLATE
#undef DEFAULT_TERM_INLINER

#endif
