#ifndef DAG_MOVE_ACCEPTOR_HPP
#define DAG_MOVE_ACCEPTOR_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>

// Accepts a move of shared syntax or keeps the model as it is, the way a candidate is chosen over the cut as it is:
// keeping weighs e^(0 / temperature) and the move e^(gain / temperature), gain being the nodes the move saves, and one
// is drawn by weight, keeping first. The temperature is read afresh for every move.
template<typename IGetTemperature, typename IDraw>
struct dag_move_acceptor {
    dag_move_acceptor(IGetTemperature& get_temperature, IDraw& draw);
    bool accept_move(long long gain);
private:
    // How finely a draw splits the total weight.
    static constexpr size_t k_resolution = 1000000000;
    IGetTemperature& get_temperature_;
    IDraw& draw_;
};

#define DAG_MOVE_ACCEPTOR_TEMPLATE template<typename IGetTemperature, typename IDraw>
#define DAG_MOVE_ACCEPTOR dag_move_acceptor<IGetTemperature, IDraw>

DAG_MOVE_ACCEPTOR_TEMPLATE
DAG_MOVE_ACCEPTOR::dag_move_acceptor(IGetTemperature& get_temperature, IDraw& draw)
    : get_temperature_(get_temperature)
    , draw_(draw) {}

// Weighs both against the better, so it weighs 1 and no weight overflows or rounds to zero.
DAG_MOVE_ACCEPTOR_TEMPLATE
bool DAG_MOVE_ACCEPTOR::accept_move(long long gain) {
    const long long best = std::max(0LL, gain);
    const double temperature = get_temperature_.get_temperature();
    const double keeping = std::exp(static_cast<double>(0 - best) / temperature);
    const double moving = std::exp(static_cast<double>(gain - best) / temperature);
    const double drawn =
        static_cast<double>(draw_.draw(k_resolution)) / static_cast<double>(k_resolution) * (keeping + moving);
    return drawn >= keeping;
}

#undef DAG_MOVE_ACCEPTOR_TEMPLATE
#undef DAG_MOVE_ACCEPTOR

#endif
