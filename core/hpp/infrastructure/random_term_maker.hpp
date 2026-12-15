#ifndef RANDOM_TERM_MAKER_HPP
#define RANDOM_TERM_MAKER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/term.hpp"
#include "debug_assert.hpp"

// How deep a random term may grow, unless the caller says otherwise.
inline constexpr size_t k_core_default_max_term_depth = 16;

// Makes a random term over some input bits and the vocabulary: at each node, as likely a leaf (an input or a constant,
// each as likely) as a call of a definition that takes bits (each as likely), whose children are grown the same way.
// At the deepest level only leaves. Any term no deeper than that has a chance, smaller the larger it is: what lets
// the search reach every model.
template<typename IGetDefinitions, typename IDraw>
struct random_term_maker {
    random_term_maker(IGetDefinitions& get_definitions, IDraw& draw,
                      size_t max_depth = k_core_default_max_term_depth);
    term make_term(size_t parameter_count);
private:
    term grow_term(size_t parameter_count, size_t depth,
                   const std::vector<std::shared_ptr<const function_definition>>& constants,
                   const std::vector<std::shared_ptr<const function_definition>>& operators);

    IGetDefinitions& get_definitions_;
    IDraw& draw_;
    size_t max_depth_;
};

#define RANDOM_TERM_MAKER_TEMPLATE template<typename IGetDefinitions, typename IDraw>
#define RANDOM_TERM_MAKER random_term_maker<IGetDefinitions, IDraw>

RANDOM_TERM_MAKER_TEMPLATE
RANDOM_TERM_MAKER::random_term_maker(IGetDefinitions& get_definitions, IDraw& draw, size_t max_depth)
    : get_definitions_(get_definitions)
    , draw_(draw)
    , max_depth_(max_depth) {}

RANDOM_TERM_MAKER_TEMPLATE
term RANDOM_TERM_MAKER::make_term(size_t parameter_count) {
    std::vector<std::shared_ptr<const function_definition>> constants;
    std::vector<std::shared_ptr<const function_definition>> operators;
    for (const std::shared_ptr<const function_definition>& definition : get_definitions_.get_definitions())
        (definition->parameter_count == 0 ? constants : operators).push_back(definition);
    return grow_term(parameter_count, 0, constants, operators);
}

// Recursive: one level per depth.
RANDOM_TERM_MAKER_TEMPLATE
term RANDOM_TERM_MAKER::grow_term(size_t parameter_count, size_t depth,
                                  const std::vector<std::shared_ptr<const function_definition>>& constants,
                                  const std::vector<std::shared_ptr<const function_definition>>& operators) {
    const size_t leaf_count = parameter_count + constants.size();
    DEBUG_ASSERT(leaf_count > 0);
    const bool leaf = depth >= max_depth_ || operators.empty() || draw_.draw(2) == 0;
    if (leaf) {
        const size_t chosen = draw_.draw(leaf_count);
        if (chosen < parameter_count) return term{.content = term::param{.index = chosen}};
        return term{.content = term::call{.definition = constants[chosen - parameter_count], .children = {}}};
    }
    const std::shared_ptr<const function_definition>& chosen = operators[draw_.draw(operators.size())];
    std::vector<term> children;
    for (size_t child = 0; child < chosen->parameter_count; ++child)
        children.push_back(grow_term(parameter_count, depth + 1, constants, operators));
    return term{.content = term::call{.definition = chosen, .children = std::move(children)}};
}

#undef RANDOM_TERM_MAKER_TEMPLATE
#undef RANDOM_TERM_MAKER

#endif
