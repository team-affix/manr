#ifndef POLY_FIT_MCTS_MANIFEST_HPP
#define POLY_FIT_MCTS_MANIFEST_HPP

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
#include "composition/poly_fit_rules_manifest.hpp"
#include "composition/poly_kernel_manifest.hpp"
#include "infrastructure/memoizing_detector.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/mcts_path_walker.hpp"
#include "infrastructure/mcts_simulator.hpp"
#include "infrastructure/derivation_tracer.hpp"
#include "infrastructure/search_record.hpp"
#include "infrastructure/uct_value_manifest.hpp"
#include "infrastructure/value_table.hpp"
#include "infrastructure/visits_table.hpp"
#include "value_objects/poly_fit_limits.hpp"
#include "value_objects/poly_limits.hpp"
#include "value_objects/poly_sample.hpp"

// `poly_fit_manifest` with Monte Carlo tree search in place of best-first: the same rules, searched by probing
// simulations that are credited with the smallest expression they reach.
struct poly_fit_mcts_manifest {
    using rule_set_t = poly_fit_rules_manifest;
    struct visits_t : monte_carlo::visits_table<uint64_t, std::unordered_map> {
        using monte_carlo::visits_table<uint64_t, std::unordered_map>::visits_table;
    };
    struct values_t : monte_carlo::value_table<uint64_t, double, std::unordered_map> {
        using monte_carlo::value_table<uint64_t, double, std::unordered_map>::value_table;
    };
    using uct_base_t = monte_carlo::uct_value_manifest<
        uint64_t, size_t, double, visits_t, visits_t, values_t, values_t, mcts_path_walker,
        std::vector<size_t>, std::vector<size_t>, std::mt19937>;
    struct uct_t : uct_base_t {
        using uct_base_t::uct_base_t;
    };
    struct memo_t : memoizing_detector<rule_set_t::rules_t> {
        using memoizing_detector<rule_set_t::rules_t>::memoizing_detector;
    };
    using simulator_base_t = mcts_simulator<memo_t, expr_cost_measurer, uct_base_t::chooser_t, uct_base_t::delta_t,
                                            uct_base_t::terminator_t, search_record, search_record, search_record,
                                            search_record, search_record, search_record>;
    struct simulator_t : simulator_base_t {
        using simulator_base_t::simulator_base_t;
    };
    struct tracer_t : derivation_tracer<search_record> {
        using derivation_tracer<search_record>::derivation_tracer;
    };

    poly_fit_mcts_manifest(size_t arity,
                           const std::vector<poly_sample>& samples,
                           const poly_limits& limits,
                           const poly_fit_limits& fit_limits,
                           size_t probing_depth,
                           size_t max_simulations,
                           double exploration_constant,
                           uint32_t seed);

    poly_kernel_manifest kernel_;
    rule_set_t rule_set_;
    visits_t visits_;
    values_t values_;
    std::mt19937 rng_;
    uct_t uct_;
    memo_t memo_;
    search_record record_;
    simulator_t simulator_;
    tracer_t tracer_;
};

#endif
