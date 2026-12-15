#ifndef BOOLEAN_ENUMERATING_SYNTHESIZER_HPP
#define BOOLEAN_ENUMERATING_SYNTHESIZER_HPP

#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// How many trees one data set may try, how many nodes the largest may have, and how many fitting trees it may
// propose, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_max_candidates = 300;
inline constexpr size_t k_boolean_default_max_size = 12;
inline constexpr size_t k_boolean_default_max_fits = 32;

// Proposes every tree it finds that fits the rows, smallest first, trying trees smallest first: the inputs and the
// vocabulary's constants, then every definition of the vocabulary on smaller trees. A tree that gives the same bits
// on the rows as one tried before is not built on, so the trees built on behave differently; a fitting tree is
// proposed all the same. Stops once it has tried as many trees, or found as many fits, as it may, or reached the
// largest size.
template<typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
struct boolean_enumerating_synthesizer {
    boolean_enumerating_synthesizer(IGetDefinitions& get_definitions, IWriteTerms& write_terms,
                                    IMakeDefinition& make_definition, IMakeName& make_name,
                                    size_t max_candidates = k_boolean_default_max_candidates,
                                    size_t max_size = k_boolean_default_max_size,
                                    size_t max_fits = k_boolean_default_max_fits);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    struct tried {
        term built;
        std::vector<bool> outputs;
    };
    using level_t = std::vector<tried>;

    // The state of one enumeration: the trees kept per size, the bits already given, what was tried, what fits.
    struct search {
        const std::vector<example>& rows;
        std::vector<bool> target;
        std::vector<level_t> levels;
        std::set<std::vector<bool>> seen;
        size_t tries;
        std::vector<term> found;
    };

    void build_calls(search& state, const std::shared_ptr<const function_definition>& definition, size_t size_left,
                     std::vector<const tried*>& children);
    void try_tree(search& state, term built, std::vector<bool> outputs);
    bool done(const search& state) const;

    IGetDefinitions& get_definitions_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    size_t max_candidates_;
    size_t max_size_;
    size_t max_fits_;
};

#define BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE                                                                     \
    template<typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
#define BOOLEAN_ENUMERATING_SYNTHESIZER                                                                              \
    boolean_enumerating_synthesizer<IGetDefinitions, IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE
BOOLEAN_ENUMERATING_SYNTHESIZER::boolean_enumerating_synthesizer(IGetDefinitions& get_definitions,
                                                                 IWriteTerms& write_terms,
                                                                 IMakeDefinition& make_definition,
                                                                 IMakeName& make_name, size_t max_candidates,
                                                                 size_t max_size, size_t max_fits)
    : get_definitions_(get_definitions)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , max_candidates_(max_candidates)
    , max_size_(max_size)
    , max_fits_(max_fits) {}

BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_ENUMERATING_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    search state{.rows = rows, .target = {}, .levels = {}, .seen = {}, .tries = 0, .found = {}};
    for (const example& row : rows)
        state.target.push_back(row.output);
    state.levels.reserve(max_size_ + 1);
    state.levels.emplace_back();
    state.levels.emplace_back();
    for (size_t index = 0; index < signature.parameter_count; ++index) {
        std::vector<bool> outputs;
        for (const example& row : rows)
            outputs.push_back(row.inputs[index]);
        try_tree(state, term{.content = term::param{.index = index}}, std::move(outputs));
    }
    std::vector<const tried*> children;
    for (size_t size = 1; size <= max_size_ && !done(state); ++size) {
        if (size > 1) state.levels.emplace_back();
        for (const std::shared_ptr<const function_definition>& definition : get_definitions_.get_definitions()) {
            const bool fits_size = definition->parameter_count < size;
            if (!fits_size) continue;
            build_calls(state, definition, size - 1, children);
        }
    }
    std::vector<std::shared_ptr<const function_definition>> proposed;
    for (const term& found : state.found)
        proposed.push_back(make_definition_.make_definition(
            make_name_.make_name(), write_terms_.write_terms(signature.parameter_count, {found})));
    return proposed;
}

// Whether the enumeration has tried as many trees, or found as many fits, as it may.
BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE
bool BOOLEAN_ENUMERATING_SYNTHESIZER::done(const search& state) const {
    return state.tries >= max_candidates_ || state.found.size() >= max_fits_;
}

// Chooses the definition's next child among kept trees whose sizes leave room for the rest, then, with every child
// chosen and the sizes used up exactly, tries the call. Recursive: one level per child.
BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE
void BOOLEAN_ENUMERATING_SYNTHESIZER::build_calls(search& state,
                                                  const std::shared_ptr<const function_definition>& definition,
                                                  size_t size_left, std::vector<const tried*>& children) {
    if (done(state)) return;
    const size_t children_left = definition->parameter_count - children.size();
    if (children_left == 0) {
        if (size_left != 0) return;
        std::vector<term> built_children;
        for (const tried* const child : children)
            built_children.push_back(child->built);
        std::vector<bool> outputs;
        for (size_t row = 0; row < state.rows.size(); ++row) {
            std::vector<bool> arguments;
            for (const tried* const child : children)
                arguments.push_back(child->outputs[row]);
            record scratch{.output = false, .steps = 0, .evaluations = {}};
            size_t remaining_steps = std::numeric_limits<size_t>::max();
            try {
                outputs.push_back(definition->callable(scratch, remaining_steps, arguments));
            } catch (const evaluation_failure&) {
                return;
            }
        }
        try_tree(state,
                 term{.content = term::call{.definition = definition, .children = std::move(built_children)}},
                 std::move(outputs));
        return;
    }
    const size_t largest = size_left - (children_left - 1);
    for (size_t child_size = 1; child_size <= largest && child_size < state.levels.size(); ++child_size) {
        const level_t& level = state.levels[child_size];
        for (size_t index = 0; index < level.size(); ++index) {
            children.push_back(&level[index]);
            build_calls(state, definition, size_left - child_size, children);
            children.pop_back();
        }
    }
}

// Counts a tree as tried and keeps it, at the size being built, unless an earlier tree gave the same bits.
BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE
void BOOLEAN_ENUMERATING_SYNTHESIZER::try_tree(search& state, term built, std::vector<bool> outputs) {
    if (done(state)) return;
    ++state.tries;
    if (outputs == state.target) state.found.push_back(built);
    if (!state.seen.insert(outputs).second) return;
    state.levels.back().push_back(tried{.built = std::move(built), .outputs = std::move(outputs)});
}

#undef BOOLEAN_ENUMERATING_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_ENUMERATING_SYNTHESIZER

#endif
