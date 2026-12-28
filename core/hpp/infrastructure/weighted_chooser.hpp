#ifndef WEIGHTED_CHOOSER_HPP
#define WEIGHTED_CHOOSER_HPP

#include <cstddef>
#include "value_objects/choice_options.hpp"
#include "debug_assert.hpp"

// Chooses one of some options at random, each as likely as its weight is of their total, or, with no weights, every
// one as likely. It draws one number: out of the count, or out of the total weight, and the option is the one whose
// share of the total, the options laid end to end in order, holds it.
template<typename IDraw>
struct weighted_chooser {
    weighted_chooser(IDraw& draw);
    size_t choose(const choice_options& options);
private:
    IDraw& draw_;
};

#define WEIGHTED_CHOOSER_TEMPLATE template<typename IDraw>
#define WEIGHTED_CHOOSER weighted_chooser<IDraw>

WEIGHTED_CHOOSER_TEMPLATE
WEIGHTED_CHOOSER::weighted_chooser(IDraw& draw)
    : draw_(draw) {}

WEIGHTED_CHOOSER_TEMPLATE
size_t WEIGHTED_CHOOSER::choose(const choice_options& options) {
    DEBUG_ASSERT(options.count > 0);
    if (options.weights.empty()) return draw_.draw(options.count);
    DEBUG_ASSERT(options.weights.size() == options.count);
    size_t total = 0;
    for (const size_t weight : options.weights)
        total += weight;
    DEBUG_ASSERT(total > 0);
    size_t drawn = draw_.draw(total);
    for (size_t index = 0; index < options.count; ++index) {
        if (drawn < options.weights[index]) return index;
        drawn -= options.weights[index];
    }
    DEBUG_ASSERT(false);
    return options.count - 1;
}

#undef WEIGHTED_CHOOSER_TEMPLATE
#undef WEIGHTED_CHOOSER

#endif
