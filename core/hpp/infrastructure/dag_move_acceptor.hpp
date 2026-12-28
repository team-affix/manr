#ifndef DAG_MOVE_ACCEPTOR_HPP
#define DAG_MOVE_ACCEPTOR_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include "value_objects/choice_options.hpp"

// Accepts a move of shared syntax or keeps the model as it is, the way a candidate is chosen over the cut as it is:
// keeping weighs e^(0 / temperature) and the move e^(gain / temperature), gain being the nodes the move saves, and one
// is chosen of the two, keeping first, the weights laid over a billion. The temperature is read afresh for every move.
template<typename IGetTemperature, typename IChoose>
struct dag_move_acceptor {
    dag_move_acceptor(IGetTemperature& get_temperature, IChoose& choose);
    bool accept_move(long long gain);
private:
    // How finely the weights are laid out.
    static constexpr size_t k_resolution = 1000000000;
    IGetTemperature& get_temperature_;
    IChoose& choose_;
};

#define DAG_MOVE_ACCEPTOR_TEMPLATE template<typename IGetTemperature, typename IChoose>
#define DAG_MOVE_ACCEPTOR dag_move_acceptor<IGetTemperature, IChoose>

DAG_MOVE_ACCEPTOR_TEMPLATE
DAG_MOVE_ACCEPTOR::dag_move_acceptor(IGetTemperature& get_temperature, IChoose& choose)
    : get_temperature_(get_temperature)
    , choose_(choose) {}

// Weighs both against the better, so it weighs 1 and no weight overflows or rounds to zero.
DAG_MOVE_ACCEPTOR_TEMPLATE
bool DAG_MOVE_ACCEPTOR::accept_move(long long gain) {
    const long long best = std::max(0LL, gain);
    const double temperature = get_temperature_.get_temperature();
    const double keeping = std::exp(static_cast<double>(0 - best) / temperature);
    const double moving = std::exp(static_cast<double>(gain - best) / temperature);
    // Keeping weighs its share of a billion, rounded up, and moving the rest.
    const double kept_share = keeping / (keeping + moving) * static_cast<double>(k_resolution);
    const size_t kept = std::min(k_resolution, static_cast<size_t>(std::ceil(kept_share)));
    const size_t chosen = choose_.choose(choice_options{.count = 2, .weights = {kept, k_resolution - kept}});
    return chosen == 1;
}

#undef DAG_MOVE_ACCEPTOR_TEMPLATE
#undef DAG_MOVE_ACCEPTOR

#endif
