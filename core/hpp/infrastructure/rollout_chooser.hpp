#ifndef ROLLOUT_CHOOSER_HPP
#define ROLLOUT_CHOOSER_HPP

#include <cstddef>
#include "value_objects/choice_options.hpp"

// Chooses an option for a tree search past the end of its tree, where it has learned nothing: by the chooser it is
// handed, which reads the options' weights.
template<typename IChoose>
struct rollout_chooser {
    rollout_chooser(IChoose& choose);
    size_t rollout_choose(const choice_options& get_choice_count, const choice_options& get_choice_at);
private:
    IChoose& choose_;
};

#define ROLLOUT_CHOOSER_TEMPLATE template<typename IChoose>
#define ROLLOUT_CHOOSER rollout_chooser<IChoose>

ROLLOUT_CHOOSER_TEMPLATE
ROLLOUT_CHOOSER::rollout_chooser(IChoose& choose)
    : choose_(choose) {}

ROLLOUT_CHOOSER_TEMPLATE
size_t ROLLOUT_CHOOSER::rollout_choose(const choice_options& get_choice_count, const choice_options&) {
    return choose_.choose(get_choice_count);
}

#undef ROLLOUT_CHOOSER_TEMPLATE
#undef ROLLOUT_CHOOSER

#endif
