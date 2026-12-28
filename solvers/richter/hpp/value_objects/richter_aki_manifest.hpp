#ifndef RICHTER_AKI_MANIFEST_HPP
#define RICHTER_AKI_MANIFEST_HPP

#include <vector>
#include "infrastructure/annealing_store.hpp"
#include "infrastructure/best_model_recorder.hpp"
#include "infrastructure/best_model_store.hpp"
#include "infrastructure/cut_index.hpp"
#include "infrastructure/dag_column_store.hpp"
#include "infrastructure/dag_law_applier.hpp"
#include "infrastructure/dag_law_matcher.hpp"
#include "infrastructure/dag_merge_perturber.hpp"
#include "infrastructure/dag_model_printer.hpp"
#include "infrastructure/dag_node_walker.hpp"
#include "infrastructure/dag_syntax_store.hpp"
#include "infrastructure/episode_runner.hpp"
#include "infrastructure/helper_perturber.hpp"
#include "infrastructure/inlining_perturber.hpp"
#include "infrastructure/law_perturber.hpp"
#include "infrastructure/model_copier.hpp"
#include "infrastructure/model_perturber.hpp"
#include "infrastructure/model_restorer.hpp"
#include "infrastructure/model_store.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/root_model_store.hpp"
#include "infrastructure/seeding_chooser.hpp"
#include "infrastructure/size_suffix_store.hpp"
#include "infrastructure/vocabulary_refresher.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "value_objects/richter_aki_settings.hpp"
#include "value_objects/richter_dag_manifest.hpp"
#include "value_objects/richter_mallet_manifest.hpp"
#include "value_objects/richter_monte_carlo_manifest.hpp"
#include "value_objects/richter_oldham_manifest.hpp"
#include "value_objects/sample.hpp"

// Aki: Oldham's moves, chosen by a tree search instead of drawn. An episode starts again from the start model and makes
// a move at a time, as many as the episode allows; the kind of each move, and the law, the helper move or the merge it
// makes, are choices the tree search makes, which learns them in its tree and draws them by Oldham's odds past it. What
// a move draws besides (the cuts a synthesis move weighs, how a cut grows, what the synthesizers try, whether a move is
// kept) is drawn from a seed that is the path of choices so far, so a path made again makes the same model. The
// episode's reward is the smallest model it held. Constituents are declared in dependency order.
struct richter_aki_manifest {
    using dag_t = richter_dag_manifest;
    struct chooser_t : seeding_chooser<richter_monte_carlo_manifest::chooser_t, richter_monte_carlo_manifest::cursor_t,
                                       random_source> {
        using seeding_chooser<richter_monte_carlo_manifest::chooser_t, richter_monte_carlo_manifest::cursor_t,
                              random_source>::seeding_chooser;
    };
    struct inlining_perturber_t : inlining_perturber<dag_syntax_store, dag_syntax_store, dag_t::call_inliner_t,
                                                     chooser_t> {
        using inlining_perturber<dag_syntax_store, dag_syntax_store, dag_t::call_inliner_t,
                                 chooser_t>::inlining_perturber;
    };
    struct law_applier_t
        : dag_law_applier<dag_syntax_store, dag_syntax_store, dag_law_matcher, dag_t::cut_reader_t,
                          dag_t::term_writer_t, dag_t::definition_maker_t, name_maker, dag_syntax_store,
                          dag_t::gain_finder_t, dag_t::candidate_writer_t, chooser_t> {
        using dag_law_applier<dag_syntax_store, dag_syntax_store, dag_law_matcher, dag_t::cut_reader_t,
                              dag_t::term_writer_t, dag_t::definition_maker_t, name_maker, dag_syntax_store,
                              dag_t::gain_finder_t, dag_t::candidate_writer_t, chooser_t>::dag_law_applier;
    };
    struct law_perturber_t : law_perturber<law_applier_t, inlining_perturber_t, annealing_store, chooser_t> {
        using law_perturber<law_applier_t, inlining_perturber_t, annealing_store, chooser_t>::law_perturber;
    };
    struct helper_perturber_t : helper_perturber<dag_t::helper_reuser_t, dag_t::helper_creator_t, chooser_t> {
        using helper_perturber<dag_t::helper_reuser_t, dag_t::helper_creator_t, chooser_t>::helper_perturber;
    };
    struct merge_perturber_t
        : dag_merge_perturber<dag_syntax_store, dag_syntax_store, dag_t::evaluation_lister_t,
                              dag_t::merge_partner_finder_t, dag_syntax_store, dag_node_walker,
                              dag_t::cascade_planner_t, dag_t::move_acceptor_t, dag_t::node_merger_t, chooser_t> {
        using dag_merge_perturber<dag_syntax_store, dag_syntax_store, dag_t::evaluation_lister_t,
                                  dag_t::merge_partner_finder_t, dag_syntax_store, dag_node_walker,
                                  dag_t::cascade_planner_t, dag_t::move_acceptor_t, dag_t::node_merger_t,
                                  chooser_t>::dag_merge_perturber;
    };
    struct model_perturber_t
        : model_perturber<chooser_t, law_perturber_t, helper_perturber_t, merge_perturber_t,
                          richter_mallet_manifest::deliberate_synthesis_perturber_t> {
        using model_perturber<chooser_t, law_perturber_t, helper_perturber_t, merge_perturber_t,
                              richter_mallet_manifest::deliberate_synthesis_perturber_t>::model_perturber;
    };
    struct model_restorer_t
        : model_restorer<dag_syntax_store, dag_column_store, cut_index, root_model_store, dag_t::model_tracer_t,
                         dag_t::model_indexer_t> {
        using model_restorer<dag_syntax_store, dag_column_store, cut_index, root_model_store, dag_t::model_tracer_t,
                             dag_t::model_indexer_t>::model_restorer;
    };
    struct vocabulary_refresher_t : vocabulary_refresher<dag_syntax_store, vocabulary_store> {
        using vocabulary_refresher<dag_syntax_store, vocabulary_store>::vocabulary_refresher;
    };
    struct model_copier_t : model_copier<dag_t::definition_maker_t> {
        using model_copier<dag_t::definition_maker_t>::model_copier;
    };
    struct best_model_recorder_t
        : best_model_recorder<dag_syntax_store, best_model_store, best_model_store, dag_model_printer, model_copier_t,
                              model_store> {
        using best_model_recorder<dag_syntax_store, best_model_store, best_model_store, dag_model_printer,
                                  model_copier_t, model_store>::best_model_recorder;
    };
    struct episode_runner_t
        : episode_runner<model_restorer_t, vocabulary_refresher_t, model_perturber_t, dag_syntax_store,
                         size_suffix_store, best_model_recorder_t, richter_monte_carlo_manifest::ender_t> {
        using episode_runner<model_restorer_t, vocabulary_refresher_t, model_perturber_t, dag_syntax_store,
                             size_suffix_store, best_model_recorder_t,
                             richter_monte_carlo_manifest::ender_t>::episode_runner;
    };

    richter_aki_manifest(const richter_aki_settings& settings, const std::vector<sample>& samples);

    richter_oldham_manifest oldham_;
    richter_monte_carlo_manifest monte_carlo_;
    chooser_t chooser_;
    inlining_perturber_t inlining_perturber_;
    law_applier_t law_applier_;
    law_perturber_t law_perturber_;
    helper_perturber_t helper_perturber_;
    merge_perturber_t merge_perturber_;
    model_perturber_t model_perturber_;
    root_model_store root_model_store_;
    model_restorer_t model_restorer_;
    vocabulary_refresher_t vocabulary_refresher_;
    model_copier_t model_copier_;
    model_store best_model_;
    best_model_recorder_t best_model_recorder_;
    episode_runner_t episode_runner_;
};

#endif
