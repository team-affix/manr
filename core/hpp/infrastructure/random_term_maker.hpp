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

// Makes a random term over some input bits and the vocabulary: at each node, a definition that takes bits is drawn
// (each as likely) and called with a chance, in thousandths, of the children chance over the number of bits it
// takes, its children grown the same way; else the node is a leaf (an input or a constant, each as likely). So a node
// brings in as many children on average as the children chance says, whatever the definitions take: below a
// thousand, terms stay small and larger ones grow ever rarer. At the deepest level only leaves. Any term no deeper than that has a
// chance, smaller the larger it is: what lets the search reach every model.
template<typename IGetDefinitions, typename IDraw>
struct random_term_maker {
    random_term_maker(IGetDefinitions& get_definitions, IDraw& draw, size_t children_permille,
                      size_t max_depth = k_core_default_max_term_depth);
    term make_term(size_t parameter_count);
private:
    term grow_term(size_t parameter_count, size_t depth,
                   const std::vector<std::shared_ptr<const function_definition>>& constants,
                   const std::vector<std::shared_ptr<const function_definition>>& operators);

    IGetDefinitions& get_definitions_;
    IDraw& draw_;
    size_t children_permille_;
    size_t max_depth_;
};

#define RANDOM_TERM_MAKER_TEMPLATE template<typename IGetDefinitions, typename IDraw>
#define RANDOM_TERM_MAKER random_term_maker<IGetDefinitions, IDraw>

RANDOM_TERM_MAKER_TEMPLATE
RANDOM_TERM_MAKER::random_term_maker(IGetDefinitions& get_definitions, IDraw& draw, size_t children_permille,
                                     size_t max_depth)
    : get_definitions_(get_definitions)
    , draw_(draw)
    , children_permille_(children_permille)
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
    const bool deepest = depth >= max_depth_ || operators.empty();
    const std::shared_ptr<const function_definition> chosen =
        deepest ? nullptr : operators[draw_.draw(operators.size())];
    const bool called = chosen != nullptr && draw_.draw(1000 * chosen->parameter_count) < children_permille_;
    if (!called) {
        const size_t leaf = draw_.draw(leaf_count);
        if (leaf < parameter_count) return term{.content = term::param{.index = leaf}};
        return term{.content = term::call{.definition = constants[leaf - parameter_count], .children = {}}};
    }
    std::vector<term> children;
    for (size_t child = 0; child < chosen->parameter_count; ++child)
        children.push_back(grow_term(parameter_count, depth + 1, constants, operators));
    return term{.content = term::call{.definition = chosen, .children = std::move(children)}};
}

#undef RANDOM_TERM_MAKER_TEMPLATE
#undef RANDOM_TERM_MAKER

#endif
