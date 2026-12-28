#ifndef SEEDING_CHOOSER_HPP
#define SEEDING_CHOOSER_HPP

#include <cstddef>
#include "value_objects/choice_options.hpp"

// Chooses an option by the chooser it wraps, then seeds the draws with the node of the search tree the choice led to,
// so what is drawn between two choices depends on the path of choices alone, and a path made again makes the same
// model again.
template<typename IChoose, typename IGetCurrentNode, typename ISeedDraws>
struct seeding_chooser {
    seeding_chooser(IChoose& choose, IGetCurrentNode& get_current_node, ISeedDraws& seed_draws);
    size_t choose(const choice_options& options);
private:
    IChoose& choose_;
    IGetCurrentNode& get_current_node_;
    ISeedDraws& seed_draws_;
};

#define SEEDING_CHOOSER_TEMPLATE template<typename IChoose, typename IGetCurrentNode, typename ISeedDraws>
#define SEEDING_CHOOSER seeding_chooser<IChoose, IGetCurrentNode, ISeedDraws>

SEEDING_CHOOSER_TEMPLATE
SEEDING_CHOOSER::seeding_chooser(IChoose& choose, IGetCurrentNode& get_current_node, ISeedDraws& seed_draws)
    : choose_(choose)
    , get_current_node_(get_current_node)
    , seed_draws_(seed_draws) {}

SEEDING_CHOOSER_TEMPLATE
size_t SEEDING_CHOOSER::choose(const choice_options& options) {
    const size_t chosen = choose_.choose(options);
    seed_draws_.seed(get_current_node_.get_current_node());
    return chosen;
}

#undef SEEDING_CHOOSER_TEMPLATE
#undef SEEDING_CHOOSER

#endif
