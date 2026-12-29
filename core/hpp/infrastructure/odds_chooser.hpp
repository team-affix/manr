#ifndef ODDS_CHOOSER_HPP
#define ODDS_CHOOSER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/choice_options.hpp"
#include "debug_assert.hpp"

// Chooses one of some ways to go by their odds, offering only real options: a way of no odds is no option, and when
// one way is left it is taken without a choice; otherwise the ways left are offered, in order, weighed by their odds.
// Gives the index of the way taken among all. One way at least must have odds.
template<typename IChoose>
struct odds_chooser {
    odds_chooser(IChoose& choose);
    size_t choose_odds(const std::vector<size_t>& odds);
private:
    IChoose& choose_;
};

#define ODDS_CHOOSER_TEMPLATE template<typename IChoose>
#define ODDS_CHOOSER odds_chooser<IChoose>

ODDS_CHOOSER_TEMPLATE
ODDS_CHOOSER::odds_chooser(IChoose& choose)
    : choose_(choose) {}

ODDS_CHOOSER_TEMPLATE
size_t ODDS_CHOOSER::choose_odds(const std::vector<size_t>& odds) {
    std::vector<size_t> ways;
    std::vector<size_t> weights;
    for (size_t index = 0; index < odds.size(); ++index) {
        if (odds[index] == 0) continue;
        ways.push_back(index);
        weights.push_back(odds[index]);
    }
    DEBUG_ASSERT(!ways.empty());
    if (ways.size() == 1) return ways.front();
    return ways[choose_.choose(choice_options{.count = ways.size(), .weights = weights})];
}

#undef ODDS_CHOOSER_TEMPLATE
#undef ODDS_CHOOSER

#endif
