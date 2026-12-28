#ifndef RICHTER_MONTE_CARLO_MANIFEST_HPP
#define RICHTER_MONTE_CARLO_MANIFEST_HPP

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "infrastructure/best_path_child_finder.hpp"
#include "infrastructure/best_path_recorder.hpp"
#include "infrastructure/best_path_recording_terminator.hpp"
#include "infrastructure/best_path_store.hpp"
#include "infrastructure/children_store.hpp"
#include "infrastructure/choice_logger.hpp"
#include "infrastructure/choice_path_walker.hpp"
#include "infrastructure/committed_policy.hpp"
#include "infrastructure/commitment_store.hpp"
#include "infrastructure/committing_policy.hpp"
#include "infrastructure/episode_choice_log.hpp"
#include "infrastructure/episode_ender.hpp"
#include "infrastructure/in_rollout_flag.hpp"
#include "infrastructure/marking_pusher.hpp"
#include "infrastructure/max_value_update.hpp"
#include "infrastructure/mixmax_value_view.hpp"
#include "infrastructure/monte_carlo_chooser.hpp"
#include "infrastructure/number_mixer.hpp"
#include "infrastructure/paired_value_update.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/rollout_chooser.hpp"
#include "infrastructure/size_suffix_store.hpp"
#include "infrastructure/ucb1.hpp"
#include "infrastructure/uct_backprop_path.hpp"
#include "infrastructure/uct_chooser.hpp"
#include "infrastructure/uct_cursor.hpp"
#include "infrastructure/uct_terminator.hpp"
#include "infrastructure/uct_value_creditor.hpp"
#include "infrastructure/uct_visit_creditor.hpp"
#include "infrastructure/uniform_exploration_constant.hpp"
#include "infrastructure/uniform_value_update.hpp"
#include "infrastructure/value_bounds.hpp"
#include "infrastructure/value_table.hpp"
#include "infrastructure/visit_threshold.hpp"
#include "infrastructure/visits_table.hpp"
#include "infrastructure/weighted_chooser.hpp"
#include "infrastructure/widening_policy.hpp"
#include "value_objects/choice_options.hpp"
#include "value_objects/richter_monte_carlo_settings.hpp"

// The tree search that makes Aki's choices: single-player UCT whose node is the path of choices from the root, worth a
// mix of its mean and its best episode (mixmax), where an episode's reward at a node is the smallest model it held from
// that node on. A node opens more of its options the more it is visited, among those of any weight, every one as
// likely; past the tree, a rollout chooses by the options' weights. Every so many visits the search commits to the
// best path's next step, and keeps the best path. Only this search knows whether a choice is in its tree or past it.
// Constituents are declared in dependency order.
struct richter_monte_carlo_manifest {
    using node_t = uint64_t;
    struct visits_t : monte_carlo::visits_table<node_t, std::unordered_map> {
        using monte_carlo::visits_table<node_t, std::unordered_map>::visits_table;
    };
    struct values_t : monte_carlo::value_table<node_t, double, std::unordered_map> {
        using monte_carlo::value_table<node_t, double, std::unordered_map>::value_table;
    };
    struct bounds_t : monte_carlo::value_bounds<double> {
        using monte_carlo::value_bounds<double>::value_bounds;
    };
    struct commitments_t : monte_carlo::commitment_store<node_t, size_t, std::unordered_map> {
        using monte_carlo::commitment_store<node_t, size_t, std::unordered_map>::commitment_store;
    };
    struct best_path_t : monte_carlo::best_path_store<node_t, size_t, double, std::unordered_map> {
        using monte_carlo::best_path_store<node_t, size_t, double, std::unordered_map>::best_path_store;
    };
    struct walker_t : choice_path_walker<number_mixer> {
        using choice_path_walker<number_mixer>::choice_path_walker;
    };
    struct rollout_weighted_chooser_t : weighted_chooser<random_source> {
        using weighted_chooser<random_source>::weighted_chooser;
    };
    struct rollout_chooser_t : rollout_chooser<rollout_weighted_chooser_t> {
        using rollout_chooser<rollout_weighted_chooser_t>::rollout_chooser;
    };
    struct exploration_t : monte_carlo::uniform_exploration_constant<double> {
        using monte_carlo::uniform_exploration_constant<double>::uniform_exploration_constant;
    };
    struct sum_update_t : monte_carlo::uniform_value_update<node_t, values_t, values_t, size_suffix_store> {
        using monte_carlo::uniform_value_update<node_t, values_t, values_t, size_suffix_store>::uniform_value_update;
    };
    struct best_update_t : monte_carlo::max_value_update<node_t, visits_t, values_t, values_t, size_suffix_store> {
        using monte_carlo::max_value_update<node_t, visits_t, values_t, values_t, size_suffix_store>::max_value_update;
    };
    struct value_update_t : monte_carlo::paired_value_update<node_t, sum_update_t, best_update_t> {
        using monte_carlo::paired_value_update<node_t, sum_update_t, best_update_t>::paired_value_update;
    };
    struct view_t : monte_carlo::mixmax_value_view<node_t, double, visits_t, values_t, values_t> {
        using monte_carlo::mixmax_value_view<node_t, double, visits_t, values_t, values_t>::mixmax_value_view;
    };
    struct cursor_t : monte_carlo::uct_cursor<node_t> {
        using monte_carlo::uct_cursor<node_t>::uct_cursor;
    };
    struct path_t : monte_carlo::uct_backprop_path<node_t> {
        using monte_carlo::uct_backprop_path<node_t>::uct_backprop_path;
    };
    struct pusher_t : marking_pusher<path_t, size_suffix_store> {
        using marking_pusher<path_t, size_suffix_store>::marking_pusher;
    };
    struct visit_creditor_t : monte_carlo::uct_visit_creditor<node_t, path_t, visits_t, visits_t> {
        using monte_carlo::uct_visit_creditor<node_t, path_t, visits_t, visits_t>::uct_visit_creditor;
    };
    struct value_creditor_t : monte_carlo::uct_value_creditor<visit_creditor_t, path_t, value_update_t> {
        using monte_carlo::uct_value_creditor<visit_creditor_t, path_t, value_update_t>::uct_value_creditor;
    };
    struct ucb1_t : monte_carlo::ucb1<node_t, size_t, double, visits_t, view_t, bounds_t, bounds_t, walker_t,
                                      exploration_t, std::vector<size_t>, std::vector<size_t>> {
        using monte_carlo::ucb1<node_t, size_t, double, visits_t, view_t, bounds_t, bounds_t, walker_t, exploration_t,
                                std::vector<size_t>, std::vector<size_t>>::ucb1;
    };
    struct widening_t : widening_policy<visits_t, children_store, children_store, number_mixer, ucb1_t> {
        using widening_policy<visits_t, children_store, children_store, number_mixer, ucb1_t>::widening_policy;
    };
    struct child_finder_t
        : monte_carlo::best_path_child_finder<node_t, size_t, best_path_t, choice_options, choice_options> {
        using monte_carlo::best_path_child_finder<node_t, size_t, best_path_t, choice_options,
                                                  choice_options>::best_path_child_finder;
    };
    struct committing_t
        : monte_carlo::committing_policy<node_t, size_t, visits_t, walker_t, commitments_t, commitments_t,
                                         monte_carlo::visit_threshold, child_finder_t, commitments_t, widening_t,
                                         choice_options, choice_options> {
        using monte_carlo::committing_policy<node_t, size_t, visits_t, walker_t, commitments_t, commitments_t,
                                             monte_carlo::visit_threshold, child_finder_t, commitments_t, widening_t,
                                             choice_options, choice_options>::committing_policy;
    };
    struct policy_t
        : monte_carlo::committed_policy<node_t, size_t, commitments_t, committing_t, choice_options, choice_options> {
        using monte_carlo::committed_policy<node_t, size_t, commitments_t, committing_t, choice_options,
                                            choice_options>::committed_policy;
    };
    struct uct_chooser_t
        : monte_carlo::uct_chooser<node_t, size_t, visits_t, walker_t, choice_options, choice_options, policy_t,
                                   rollout_chooser_t, cursor_t, cursor_t, pusher_t, monte_carlo::in_rollout_flag,
                                   monte_carlo::in_rollout_flag> {
        using monte_carlo::uct_chooser<node_t, size_t, visits_t, walker_t, choice_options, choice_options, policy_t,
                                       rollout_chooser_t, cursor_t, cursor_t, pusher_t, monte_carlo::in_rollout_flag,
                                       monte_carlo::in_rollout_flag>::uct_chooser;
    };
    struct choice_log_t : monte_carlo::episode_choice_log<size_t> {
        using monte_carlo::episode_choice_log<size_t>::episode_choice_log;
    };
    struct logger_t
        : monte_carlo::choice_logger<size_t, choice_options, choice_options, uct_chooser_t, choice_log_t> {
        using monte_carlo::choice_logger<size_t, choice_options, choice_options, uct_chooser_t,
                                         choice_log_t>::choice_logger;
    };
    struct chooser_t : monte_carlo_chooser<logger_t> {
        using monte_carlo_chooser<logger_t>::monte_carlo_chooser;
    };
    struct uct_terminator_t
        : monte_carlo::uct_terminator<node_t, path_t, value_creditor_t, path_t, path_t, cursor_t,
                                      monte_carlo::in_rollout_flag> {
        using monte_carlo::uct_terminator<node_t, path_t, value_creditor_t, path_t, path_t, cursor_t,
                                          monte_carlo::in_rollout_flag>::uct_terminator;
    };
    struct recorder_t
        : monte_carlo::best_path_recorder<node_t, size_t, double, size_suffix_store, choice_log_t, choice_log_t,
                                          best_path_t, best_path_t, best_path_t, walker_t> {
        using monte_carlo::best_path_recorder<node_t, size_t, double, size_suffix_store, choice_log_t, choice_log_t,
                                              best_path_t, best_path_t, best_path_t, walker_t>::best_path_recorder;
    };
    struct terminator_t : monte_carlo::best_path_recording_terminator<uct_terminator_t, recorder_t> {
        using monte_carlo::best_path_recording_terminator<uct_terminator_t, recorder_t>::best_path_recording_terminator;
    };
    struct ender_t : episode_ender<terminator_t, size_suffix_store> {
        using episode_ender<terminator_t, size_suffix_store>::episode_ender;
    };

    richter_monte_carlo_manifest(const richter_monte_carlo_settings& settings);

    node_t root_;
    number_mixer mixer_;
    walker_t walker_;
    random_source rollout_source_;
    rollout_weighted_chooser_t rollout_weighted_chooser_;
    rollout_chooser_t rollout_chooser_;
    visits_t visits_;
    values_t sums_;
    values_t bests_;
    bounds_t bounds_;
    commitments_t commitments_;
    best_path_t best_path_;
    children_store children_;
    exploration_t exploration_;
    size_suffix_store sizes_;
    sum_update_t sum_update_;
    best_update_t best_update_;
    value_update_t value_update_;
    view_t view_;
    cursor_t cursor_;
    path_t path_;
    pusher_t pusher_;
    visit_creditor_t visit_creditor_;
    value_creditor_t value_creditor_;
    ucb1_t ucb1_;
    widening_t widening_;
    monte_carlo::visit_threshold threshold_;
    child_finder_t child_finder_;
    committing_t committing_;
    policy_t policy_;
    monte_carlo::in_rollout_flag in_rollout_;
    uct_chooser_t uct_chooser_;
    choice_log_t choice_log_;
    logger_t logger_;
    chooser_t chooser_;
    uct_terminator_t uct_terminator_;
    recorder_t recorder_;
    terminator_t terminator_;
    ender_t ender_;
};

#endif
