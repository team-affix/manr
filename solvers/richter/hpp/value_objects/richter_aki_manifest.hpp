#ifndef RICHTER_AKI_MANIFEST_HPP
#define RICHTER_AKI_MANIFEST_HPP

#include <vector>
#include "infrastructure/annealing_store.hpp"
#include "infrastructure/best_model_recorder.hpp"
#include "infrastructure/best_model_store.hpp"
#include "infrastructure/cut_index.hpp"
#include "infrastructure/candidate_collector.hpp"
#include "infrastructure/dag_candidate_chooser.hpp"
#include "infrastructure/dag_column_store.hpp"
#include "infrastructure/dag_cut_grower.hpp"
#include "infrastructure/dag_helper_creator.hpp"
#include "infrastructure/dag_rewrite_lister.hpp"
#include "infrastructure/dag_root_chooser.hpp"
#include "infrastructure/dag_synthesis_perturber.hpp"
#include "infrastructure/dag_wired_synthesis_perturber.hpp"
#include "infrastructure/dag_model_printer.hpp"
#include "infrastructure/dag_node_walker.hpp"
#include "infrastructure/dag_syntax_store.hpp"
#include "infrastructure/episode_runner.hpp"
#include "infrastructure/helper_call_finder.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/model_copier.hpp"
#include "infrastructure/model_restorer.hpp"
#include "infrastructure/model_store.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/odds_chooser.hpp"
#include "infrastructure/place_store.hpp"
#include "infrastructure/placed_cut_maker.hpp"
#include "infrastructure/placed_kind_chooser.hpp"
#include "infrastructure/placed_model_perturber.hpp"
#include "infrastructure/placed_move_lister.hpp"
#include "infrastructure/placed_move_maker.hpp"
#include "infrastructure/root_model_store.hpp"
#include "infrastructure/size_suffix_store.hpp"
#include "infrastructure/synthesizer_eraser.hpp"
#include "infrastructure/synthesizer_registry.hpp"
#include "infrastructure/vocabulary_refresher.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "infrastructure/wire_chooser.hpp"
#include "infrastructure/wire_proposal_collector.hpp"
#include "infrastructure/wire_proposer_eraser.hpp"
#include "infrastructure/wire_proposer_registry.hpp"
#include "proposers/choosing_wire_proposer.hpp"
#include "value_objects/richter_aki_settings.hpp"
#include "value_objects/richter_dag_manifest.hpp"
#include "value_objects/richter_mallet_manifest.hpp"
#include "value_objects/richter_monte_carlo_manifest.hpp"
#include "value_objects/richter_oldham_manifest.hpp"
#include "value_objects/sample.hpp"

// Aki: a tree search over every choice a move makes. An episode starts again from the start model, its node IDs made
// from where they were then, and makes a move at a time, as many as the episode allows. A move chooses its place, a
// node weighted by its heat and the nodes below it, then one of the kinds of move valid there: a law whose rewrite can
// be written there, inlining the helper it calls, a merge into a partner computing the same bits, reusing a helper if
// there is one, creating a helper, or cut replacement. A cut grows from the place by choices; cut replacement chooses
// its wires one at a time among the columns that separate the rows, or keeps the cut's own, and then a candidate or
// keeping the cut. Nothing else is drawn, so a path of choices made again makes the same model. The tree search
// learns the choices in its tree and draws them by their odds past it. The episode's reward is the smallest model it
// held. Constituents are declared in dependency order.
struct richter_aki_manifest {
    using dag_t = richter_dag_manifest;
    using gutenberg_t = richter_gutenberg_manifest;
    using chooser_t = richter_monte_carlo_manifest::chooser_t;
    struct odds_chooser_t : odds_chooser<chooser_t> {
        using odds_chooser<chooser_t>::odds_chooser;
    };
    struct root_chooser_t
        : dag_root_chooser<dag_syntax_store, dag_syntax_store, dag_syntax_store, dag_node_walker, odds_chooser_t> {
        using dag_root_chooser<dag_syntax_store, dag_syntax_store, dag_syntax_store, dag_node_walker,
                               odds_chooser_t>::dag_root_chooser;
    };
    struct cut_grower_t : dag_cut_grower<dag_syntax_store, odds_chooser_t> {
        using dag_cut_grower<dag_syntax_store, odds_chooser_t>::dag_cut_grower;
    };
    struct cut_maker_t : placed_cut_maker<place_store, cut_grower_t> {
        using placed_cut_maker<place_store, cut_grower_t>::placed_cut_maker;
    };
    struct rewrite_lister_t : dag_rewrite_lister<dag_t::law_rewriter_t> {
        using dag_rewrite_lister<dag_t::law_rewriter_t>::dag_rewrite_lister;
    };
    struct candidate_chooser_t : dag_candidate_chooser<dag_t::gain_finder_t, annealing_store, chooser_t> {
        using dag_candidate_chooser<dag_t::gain_finder_t, annealing_store, chooser_t>::dag_candidate_chooser;
    };
    struct candidate_collector_t : candidate_collector<synthesizer_registry> {
        using candidate_collector<synthesizer_registry>::candidate_collector;
    };
    struct helper_synthesis_perturber_t
        : dag_synthesis_perturber<cut_maker_t, dag_t::cut_reader_t, dag_t::cut_row_deduplicator_t,
                                  candidate_collector_t, candidate_chooser_t, dag_t::candidate_writer_t,
                                  dag_t::node_cooler_t> {
        using dag_synthesis_perturber<cut_maker_t, dag_t::cut_reader_t, dag_t::cut_row_deduplicator_t,
                                      candidate_collector_t, candidate_chooser_t, dag_t::candidate_writer_t,
                                      dag_t::node_cooler_t>::dag_synthesis_perturber;
    };
    struct helper_creator_t
        : dag_helper_creator<cut_maker_t, dag_t::cut_reader_t, dag_t::partner_finder_t, dag_t::cut_indexer_t,
                             dag_t::cut_extractor_t, dag_t::wired_call_maker_t, dag_t::candidate_writer_t,
                             name_maker> {
        using dag_helper_creator<cut_maker_t, dag_t::cut_reader_t, dag_t::partner_finder_t, dag_t::cut_indexer_t,
                                 dag_t::cut_extractor_t, dag_t::wired_call_maker_t, dag_t::candidate_writer_t,
                                 name_maker>::dag_helper_creator;
    };
    struct wire_proposer_t : choosing_wire_proposer<odds_chooser_t, column_joiner, informative_wire_weigher,
                                                    gutenberg_t::sufficiency_tester_t> {
        using choosing_wire_proposer<odds_chooser_t, column_joiner, informative_wire_weigher,
                                     gutenberg_t::sufficiency_tester_t>::choosing_wire_proposer;
    };
    struct wire_proposal_collector_t : wire_proposal_collector<wire_proposer_registry> {
        using wire_proposal_collector<wire_proposer_registry>::wire_proposal_collector;
    };
    struct wire_chooser_t : wire_chooser<chooser_t> {
        using wire_chooser<chooser_t>::wire_chooser;
    };
    struct synthesis_perturber_t
        : dag_wired_synthesis_perturber<cut_maker_t, dag_t::cut_reader_t, gutenberg_t::wire_candidate_finder_t,
                                        wire_proposal_collector_t, wire_chooser_t, cut_rewirer,
                                        dag_t::cut_row_deduplicator_t, candidate_collector_t, candidate_chooser_t,
                                        dag_t::candidate_writer_t, dag_t::node_cooler_t, rewiring_store,
                                        rewiring_store> {
        using dag_wired_synthesis_perturber<cut_maker_t, dag_t::cut_reader_t, gutenberg_t::wire_candidate_finder_t,
                                            wire_proposal_collector_t, wire_chooser_t, cut_rewirer,
                                            dag_t::cut_row_deduplicator_t, candidate_collector_t,
                                            candidate_chooser_t, dag_t::candidate_writer_t, dag_t::node_cooler_t,
                                            rewiring_store, rewiring_store>::dag_wired_synthesis_perturber;
    };
    struct move_lister_t
        : placed_move_lister<rewrite_lister_t, helper_call_finder, dag_t::evaluation_lister_t, evaluation_picker,
                             dag_t::merge_lister_t, dag_syntax_store> {
        using placed_move_lister<rewrite_lister_t, helper_call_finder, dag_t::evaluation_lister_t, evaluation_picker,
                                 dag_t::merge_lister_t, dag_syntax_store>::placed_move_lister;
    };
    struct kind_chooser_t : placed_kind_chooser<annealing_store, odds_chooser_t> {
        using placed_kind_chooser<annealing_store, odds_chooser_t>::placed_kind_chooser;
    };
    struct move_maker_t
        : placed_move_maker<dag_t::candidate_writer_t, dag_t::call_inliner_t, dag_t::node_merger_t,
                            helper_synthesis_perturber_t, helper_creator_t, synthesis_perturber_t, odds_chooser_t> {
        using placed_move_maker<dag_t::candidate_writer_t, dag_t::call_inliner_t, dag_t::node_merger_t,
                                helper_synthesis_perturber_t, helper_creator_t, synthesis_perturber_t,
                                odds_chooser_t>::placed_move_maker;
    };
    struct model_perturber_t
        : placed_model_perturber<root_chooser_t, place_store, move_lister_t, kind_chooser_t, move_maker_t> {
        using placed_model_perturber<root_chooser_t, place_store, move_lister_t, kind_chooser_t,
                                     move_maker_t>::placed_model_perturber;
    };
    struct model_restorer_t
        : model_restorer<dag_syntax_store, dag_column_store, cut_index, root_model_store, helper_call_finder,
                         root_model_store, id_store, dag_t::model_tracer_t, dag_t::model_indexer_t> {
        using model_restorer<dag_syntax_store, dag_column_store, cut_index, root_model_store, helper_call_finder,
                             root_model_store, id_store, dag_t::model_tracer_t,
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
    odds_chooser_t odds_chooser_;
    root_chooser_t root_chooser_;
    cut_grower_t cut_grower_;
    place_store place_store_;
    cut_maker_t cut_maker_;
    rewrite_lister_t rewrite_lister_;
    candidate_chooser_t candidate_chooser_;
    synthesizer_eraser<dag_t::bdd_synthesizer_t> bdd_eraser_;
    synthesizer_eraser<dag_t::enumerating_synthesizer_t> enumerating_eraser_;
    synthesizer_eraser<dag_t::helper_synthesizer_t> helper_eraser_;
    synthesizer_registry synthesizer_registry_;
    candidate_collector_t candidate_collector_;
    synthesizer_registry helper_registry_;
    candidate_collector_t helper_collector_;
    helper_synthesis_perturber_t helper_synthesis_perturber_;
    helper_creator_t helper_creator_;
    wire_proposer_t wire_proposer_;
    wire_proposer_eraser<wire_proposer_t> wire_proposer_eraser_;
    wire_proposer_registry wire_proposer_registry_;
    wire_proposal_collector_t wire_proposal_collector_;
    wire_chooser_t wire_chooser_;
    synthesis_perturber_t synthesis_perturber_;
    helper_call_finder helper_call_finder_;
    move_lister_t move_lister_;
    kind_chooser_t kind_chooser_;
    move_maker_t move_maker_;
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
