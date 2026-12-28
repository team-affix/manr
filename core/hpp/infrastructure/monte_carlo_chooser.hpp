#ifndef MONTE_CARLO_CHOOSER_HPP
#define MONTE_CARLO_CHOOSER_HPP

#include <cstddef>
#include "value_objects/choice_options.hpp"
#include "debug_assert.hpp"

// Chooses an option by a Monte Carlo tree search, which alone knows whether the choice is in its tree or past it:
// the options are handed to the tree search's chooser as they are. A path of choices made again offers the same options
// again, so what the search learned of an option is still of that option.
template<typename IChooseInTree>
struct monte_carlo_chooser {
    monte_carlo_chooser(IChooseInTree& choose_in_tree);
    size_t choose(const choice_options& options);
private:
    IChooseInTree& choose_in_tree_;
};

#define MONTE_CARLO_CHOOSER_TEMPLATE template<typename IChooseInTree>
#define MONTE_CARLO_CHOOSER monte_carlo_chooser<IChooseInTree>

MONTE_CARLO_CHOOSER_TEMPLATE
MONTE_CARLO_CHOOSER::monte_carlo_chooser(IChooseInTree& choose_in_tree)
    : choose_in_tree_(choose_in_tree) {}

MONTE_CARLO_CHOOSER_TEMPLATE
size_t MONTE_CARLO_CHOOSER::choose(const choice_options& options) {
    const size_t chosen = choose_in_tree_.choose(options, options);
    DEBUG_ASSERT(chosen < options.count);
    return chosen;
}

#undef MONTE_CARLO_CHOOSER_TEMPLATE
#undef MONTE_CARLO_CHOOSER

#endif
