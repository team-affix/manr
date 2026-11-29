#include "composition/list_fit_mcts_manifest.hpp"

list_fit_mcts_manifest::list_fit_mcts_manifest(
    const std::vector<list_sample>& samples,
    const poly_limits& limits,
    const poly_fit_limits& fit_limits,
    size_t probing_depth,
    size_t max_simulations,
    double exploration_constant,
    uint32_t seed)
    : kernel_(limits)
    , rule_set_(kernel_, samples, fit_limits)
    , visits_()
    , values_()
    , rng_(seed)
    , uct_(visits_, visits_, values_, values_, rng_, exploration_constant, 0)
    , memo_(rule_set_.rules_)
    , record_()
    , simulator_(memo_, kernel_.cost_measurer_, uct_.chooser, uct_.delta, uct_.terminator, record_, record_, record_,
                 record_, record_, record_, rule_set_.initial_, probing_depth, max_simulations)
    , tracer_(record_) {}
