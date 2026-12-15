#ifndef MOVE_ACCEPTOR_HPP
#define MOVE_ACCEPTOR_HPP

#include <cmath>
#include <cstddef>

// How reluctantly the search accepts a move that grows the model, unless the caller says otherwise: a move that adds
// one node is accepted with chance e^(-1/temperature).
inline constexpr double k_core_default_temperature = 0.5;

// Accepts a move by the nodes it saves: always when it saves some or none, otherwise with a chance that falls the more
// it adds. Growing moves let the search leave a model no single shrinking step improves.
template<typename IDraw>
struct move_acceptor {
    move_acceptor(IDraw& draw, double temperature = k_core_default_temperature);
    bool accept_move(long long gain);
private:
    IDraw& draw_;
    double temperature_;
};

#define MOVE_ACCEPTOR_TEMPLATE template<typename IDraw>
#define MOVE_ACCEPTOR move_acceptor<IDraw>

MOVE_ACCEPTOR_TEMPLATE
MOVE_ACCEPTOR::move_acceptor(IDraw& draw, double temperature)
    : draw_(draw)
    , temperature_(temperature) {}

MOVE_ACCEPTOR_TEMPLATE
bool MOVE_ACCEPTOR::accept_move(long long gain) {
    if (gain >= 0) return true;
    constexpr size_t resolution = 1000000;
    const double chance = std::exp(static_cast<double>(gain) / temperature_);
    return static_cast<double>(draw_.draw(resolution)) < chance * static_cast<double>(resolution);
}

#undef MOVE_ACCEPTOR_TEMPLATE
#undef MOVE_ACCEPTOR

#endif
