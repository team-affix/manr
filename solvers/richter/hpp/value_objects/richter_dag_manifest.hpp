#ifndef RICHTER_DAG_MANIFEST_HPP
#define RICHTER_DAG_MANIFEST_HPP

#include <memory>
#include <vector>
#include "infrastructure/accuracy_measurer.hpp"
#include "infrastructure/annealing_store.hpp"
#include "infrastructure/best_model_store.hpp"
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/boolean_and_callable.hpp"
#include "infrastructure/boolean_constant_callable.hpp"
#include "infrastructure/boolean_not_callable.hpp"
#include "infrastructure/boolean_or_callable.hpp"
#include "infrastructure/boolean_xor_callable.hpp"
#include "infrastructure/candidate_collector.hpp"
#include "infrastructure/column_fitter.hpp"
#include "infrastructure/cut_copier.hpp"
#include "infrastructure/cut_index.hpp"
#include "infrastructure/cut_indexer.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_row_deduplicator.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/dag_body_writer.hpp"
#include "infrastructure/dag_call_indexer.hpp"
#include "infrastructure/dag_call_inliner.hpp"
#include "infrastructure/dag_call_unindexer.hpp"
#include "infrastructure/dag_candidate_chooser.hpp"
#include "infrastructure/dag_candidate_fitter.hpp"
#include "infrastructure/dag_candidate_writer.hpp"
#include "infrastructure/dag_cascade_planner.hpp"
#include "infrastructure/dag_column_hasher.hpp"
#include "infrastructure/dag_column_indexer.hpp"
#include "infrastructure/dag_column_store.hpp"
#include "infrastructure/dag_column_unindexer.hpp"
#include "infrastructure/dag_cut_extractor.hpp"
#include "infrastructure/dag_cut_replacer.hpp"
#include "infrastructure/dag_evaluation_lister.hpp"
#include "infrastructure/dag_expression_lister.hpp"
#include "infrastructure/dag_expression_unlister.hpp"
#include "infrastructure/dag_gain_finder.hpp"
#include "infrastructure/dag_helper_creator.hpp"
#include "infrastructure/dag_helper_reuser.hpp"
#include "infrastructure/dag_input_reader.hpp"
#include "infrastructure/dag_law_applier.hpp"
#include "infrastructure/dag_law_rewriter.hpp"
#include "infrastructure/dag_law_matcher.hpp"
#include "infrastructure/dag_merge_partner_finder.hpp"
#include "infrastructure/dag_merge_lister.hpp"
#include "infrastructure/dag_merge_perturber.hpp"
#include "infrastructure/dag_model_indexer.hpp"
#include "infrastructure/dag_model_printer.hpp"
#include "infrastructure/dag_model_searcher.hpp"
#include "infrastructure/dag_move_acceptor.hpp"
#include "infrastructure/dag_neighbourhood_warmer.hpp"
#include "infrastructure/dag_node_freer.hpp"
#include "infrastructure/dag_node_merger.hpp"
#include "infrastructure/dag_node_walker.hpp"
#include "infrastructure/dag_node_writer.hpp"
#include "infrastructure/dag_partner_finder.hpp"
#include "infrastructure/dag_cut_grower.hpp"
#include "infrastructure/dag_random_cut_maker.hpp"
#include "infrastructure/dag_root_chooser.hpp"
#include "infrastructure/odds_chooser.hpp"
#include "infrastructure/dag_record_dropper.hpp"
#include "infrastructure/dag_record_replacer.hpp"
#include "infrastructure/dag_region_finder.hpp"
#include "infrastructure/dag_syntax_store.hpp"
#include "infrastructure/dag_synthesis_perturber.hpp"
#include "infrastructure/dag_tracing_evaluator.hpp"
#include "infrastructure/dag_usage_redirector.hpp"
#include "infrastructure/dag_write_planner.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/evaluation_picker.hpp"
#include "infrastructure/example_deduplicator.hpp"
#include "infrastructure/example_transposer.hpp"
#include "infrastructure/expression_finder.hpp"
#include "infrastructure/flat_heat_store.hpp"
#include "infrastructure/helper_perturber.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/inlining_perturber.hpp"
#include "infrastructure/law_perturber.hpp"
#include "infrastructure/model_synthesizer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/node_cooler.hpp"
#include "infrastructure/plain_evaluator.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/random_term_maker.hpp"
#include "infrastructure/rank_spreader.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/sample_transposer.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/size_counter.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/subtree_reader.hpp"
#include "infrastructure/synthesizer_eraser.hpp"
#include "infrastructure/synthesizer_registry.hpp"
#include "infrastructure/term_reader.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "infrastructure/weighted_chooser.hpp"
#include "infrastructure/wired_call_maker.hpp"
#include "infrastructure/wiring_drawer.hpp"
#include "rules/boolean_law_maker.hpp"
#include "synthesizers/boolean_bdd_synthesizer.hpp"
#include "synthesizers/boolean_enumerating_synthesizer.hpp"
#include "synthesizers/boolean_random_synthesizer.hpp"
#include "synthesizers/boolean_tabled_helper_synthesizer.hpp"
#include "value_objects/richter_dag_settings.hpp"

// The Richter solver over bits on shared syntax: every expression is a graph in which a node may have several parents,
// counted once in the size. Nothing is interned: equal syntax is shared only where a move made it so, by a merge of
// two nodes with equal bits, by inlining a call whose param is read twice, or by a candidate reading an edge twice. A
// cut replacement takes every usage of the cut's root, and a node of the cut that a parent outside it uses stays. The
// search makes every move of the tree's search, and merges. The primitives are `and`, `or`, `xor`, `not`, `true` and
// `false`; the start model is the smallest that the registered synthesizers propose for each output bit, a tree for
// each; the synthesizers are those of the tabled solver. Constituents are
// declared in dependency order.
struct richter_dag_manifest {
    struct id_maker_t : id_maker<id_store, id_store> {
        using id_maker<id_store, id_store>::id_maker;
    };
    struct wiring_drawer_t : wiring_drawer<rank_spreader> {
        using wiring_drawer<rank_spreader>::wiring_drawer;
    };
    using definition_t = std::shared_ptr<const function_definition>;

    struct definition_maker_t : definition_maker<dag_tracing_evaluator> {
        using definition_maker<dag_tracing_evaluator>::definition_maker;
    };
    struct plain_evaluator_t : plain_evaluator<bit_reader> {
        using plain_evaluator<bit_reader>::plain_evaluator;
    };
    struct cut_row_deduplicator_t : cut_row_deduplicator<bit_reader> {
        using cut_row_deduplicator<bit_reader>::cut_row_deduplicator;
    };
    struct slack_finder_t : slack_finder<trace, trace, step_counter> {
        using slack_finder<trace, trace, step_counter>::slack_finder;
    };
    struct model_tracer_t : model_tracer<sample_transposer, sample_fitter, trace, trace> {
        using model_tracer<sample_transposer, sample_fitter, trace, trace>::model_tracer;
    };
    struct region_finder_t : dag_region_finder<dag_node_walker> {
        using dag_region_finder<dag_node_walker>::dag_region_finder;
    };
    struct row_reader_t : row_reader<step_counter> {
        using row_reader<step_counter>::row_reader;
    };
    struct cut_reader_t : cut_reader<region_finder_t, signature_finder, trace, evaluation_finder, row_reader_t> {
        using cut_reader<region_finder_t, signature_finder, trace, evaluation_finder, row_reader_t>::cut_reader;
    };
    struct evaluation_lister_t : dag_evaluation_lister<trace, evaluation_finder> {
        using dag_evaluation_lister<trace, evaluation_finder>::dag_evaluation_lister;
    };
    struct expression_lister_t : dag_expression_lister<dag_syntax_store, dag_syntax_store> {
        using dag_expression_lister<dag_syntax_store, dag_syntax_store>::dag_expression_lister;
    };
    struct expression_unlister_t : dag_expression_unlister<dag_syntax_store, dag_syntax_store> {
        using dag_expression_unlister<dag_syntax_store, dag_syntax_store>::dag_expression_unlister;
    };
    struct call_indexer_t
        : dag_call_indexer<dag_syntax_store, dag_syntax_store, dag_syntax_store, expression_lister_t> {
        using dag_call_indexer<dag_syntax_store, dag_syntax_store, dag_syntax_store,
                               expression_lister_t>::dag_call_indexer;
    };
    struct call_unindexer_t
        : dag_call_unindexer<dag_syntax_store, expression_unlister_t, dag_syntax_store, dag_syntax_store> {
        using dag_call_unindexer<dag_syntax_store, expression_unlister_t, dag_syntax_store,
                                 dag_syntax_store>::dag_call_unindexer;
    };
    struct column_indexer_t : dag_column_indexer<dag_column_store, dag_column_hasher, dag_column_store> {
        using dag_column_indexer<dag_column_store, dag_column_hasher, dag_column_store>::dag_column_indexer;
    };
    struct column_unindexer_t : dag_column_unindexer<dag_column_store, dag_column_store> {
        using dag_column_unindexer<dag_column_store, dag_column_store>::dag_column_unindexer;
    };
    struct node_writer_t : dag_node_writer<id_maker_t, dag_syntax_store, dag_syntax_store, call_indexer_t> {
        using dag_node_writer<id_maker_t, dag_syntax_store, dag_syntax_store, call_indexer_t>::dag_node_writer;
    };
    struct node_freer_t : dag_node_freer<dag_syntax_store, call_unindexer_t, dag_syntax_store, dag_syntax_store> {
        using dag_node_freer<dag_syntax_store, call_unindexer_t, dag_syntax_store, dag_syntax_store>::dag_node_freer;
    };
    struct usage_redirector_t : dag_usage_redirector<dag_syntax_store, dag_syntax_store, node_freer_t> {
        using dag_usage_redirector<dag_syntax_store, dag_syntax_store, node_freer_t>::dag_usage_redirector;
    };
    struct body_writer_t : dag_body_writer<node_writer_t> {
        using dag_body_writer<node_writer_t>::dag_body_writer;
    };
    struct neighbourhood_warmer_t : dag_neighbourhood_warmer<dag_syntax_store, dag_syntax_store> {
        using dag_neighbourhood_warmer<dag_syntax_store, dag_syntax_store>::dag_neighbourhood_warmer;
    };
    struct node_cooler_t : node_cooler<dag_syntax_store, dag_syntax_store> {
        using node_cooler<dag_syntax_store, dag_syntax_store>::node_cooler;
    };
    struct model_indexer_t
        : dag_model_indexer<dag_syntax_store, expression_lister_t, call_indexer_t, dag_column_store,
                            evaluation_lister_t, evaluation_picker, column_indexer_t> {
        using dag_model_indexer<dag_syntax_store, expression_lister_t, call_indexer_t, dag_column_store,
                                evaluation_lister_t, evaluation_picker, column_indexer_t>::dag_model_indexer;
    };
    struct cascade_planner_t : dag_cascade_planner<dag_syntax_store, dag_syntax_store> {
        using dag_cascade_planner<dag_syntax_store, dag_syntax_store>::dag_cascade_planner;
    };
    struct write_planner_t : dag_write_planner<dag_input_reader, dag_syntax_store, cascade_planner_t> {
        using dag_write_planner<dag_input_reader, dag_syntax_store, cascade_planner_t>::dag_write_planner;
    };
    struct gain_finder_t : dag_gain_finder<write_planner_t> {
        using dag_gain_finder<write_planner_t>::dag_gain_finder;
    };
    struct candidate_fitter_t
        : dag_candidate_fitter<cycle_detector, write_planner_t, slack_finder_t, step_counter, column_fitter> {
        using dag_candidate_fitter<cycle_detector, write_planner_t, slack_finder_t, step_counter,
                                   column_fitter>::dag_candidate_fitter;
    };
    struct record_replacer_t : dag_record_replacer<dag_record_dropper> {
        using dag_record_replacer<dag_record_dropper>::dag_record_replacer;
    };
    struct cut_replacer_t
        : dag_cut_replacer<dag_input_reader, body_writer_t, usage_redirector_t, neighbourhood_warmer_t,
                           record_replacer_t, step_counter, trace, trace, column_unindexer_t, column_indexer_t> {
        using dag_cut_replacer<dag_input_reader, body_writer_t, usage_redirector_t, neighbourhood_warmer_t,
                               record_replacer_t, step_counter, trace, trace, column_unindexer_t,
                               column_indexer_t>::dag_cut_replacer;
    };
    struct candidate_writer_t : dag_candidate_writer<candidate_fitter_t, cut_replacer_t> {
        using dag_candidate_writer<candidate_fitter_t, cut_replacer_t>::dag_candidate_writer;
    };
    struct weighted_chooser_t : weighted_chooser<random_source> {
        using weighted_chooser<random_source>::weighted_chooser;
    };
    struct odds_chooser_t : odds_chooser<weighted_chooser_t> {
        using odds_chooser<weighted_chooser_t>::odds_chooser;
    };
    struct candidate_chooser_t : dag_candidate_chooser<gain_finder_t, annealing_store, weighted_chooser_t> {
        using dag_candidate_chooser<gain_finder_t, annealing_store, weighted_chooser_t>::dag_candidate_chooser;
    };
    struct root_chooser_t
        : dag_root_chooser<dag_syntax_store, dag_syntax_store, dag_syntax_store, dag_node_walker, odds_chooser_t> {
        using dag_root_chooser<dag_syntax_store, dag_syntax_store, dag_syntax_store, dag_node_walker,
                               odds_chooser_t>::dag_root_chooser;
    };
    struct uniform_root_chooser_t
        : dag_root_chooser<dag_syntax_store, dag_syntax_store, flat_heat_store, dag_node_walker, odds_chooser_t> {
        using dag_root_chooser<dag_syntax_store, dag_syntax_store, flat_heat_store, dag_node_walker,
                               odds_chooser_t>::dag_root_chooser;
    };
    struct cut_grower_t : dag_cut_grower<dag_syntax_store, odds_chooser_t> {
        using dag_cut_grower<dag_syntax_store, odds_chooser_t>::dag_cut_grower;
    };
    struct random_cut_maker_t : dag_random_cut_maker<root_chooser_t, cut_grower_t> {
        using dag_random_cut_maker<root_chooser_t, cut_grower_t>::dag_random_cut_maker;
    };
    struct uniform_cut_maker_t : dag_random_cut_maker<uniform_root_chooser_t, cut_grower_t> {
        using dag_random_cut_maker<uniform_root_chooser_t, cut_grower_t>::dag_random_cut_maker;
    };
    struct size_counter_t : size_counter<expression_finder> {
        using size_counter<expression_finder>::size_counter;
    };
    struct term_writer_t : term_writer<id_maker_t> {
        using term_writer<id_maker_t>::term_writer;
    };
    struct term_reader_t : term_reader<subtree_reader> {
        using term_reader<subtree_reader>::term_reader;
    };
    struct random_term_maker_t : random_term_maker<vocabulary_store, random_source> {
        using random_term_maker<vocabulary_store, random_source>::random_term_maker;
    };
    struct bdd_synthesizer_t : boolean_bdd_synthesizer<term_writer_t, definition_maker_t, name_maker> {
        using boolean_bdd_synthesizer<term_writer_t, definition_maker_t, name_maker>::boolean_bdd_synthesizer;
    };
    struct enumerating_synthesizer_t
        : boolean_enumerating_synthesizer<vocabulary_store, term_writer_t, definition_maker_t, name_maker> {
        using boolean_enumerating_synthesizer<vocabulary_store, term_writer_t, definition_maker_t,
                                              name_maker>::boolean_enumerating_synthesizer;
    };
    struct helper_synthesizer_t
        : boolean_tabled_helper_synthesizer<vocabulary_store, term_writer_t, plain_evaluator_t, definition_maker_t,
                                            name_maker, wiring_drawer_t, bit_reader> {
        using boolean_tabled_helper_synthesizer<vocabulary_store, term_writer_t, plain_evaluator_t, definition_maker_t,
                                                name_maker, wiring_drawer_t,
                                                bit_reader>::boolean_tabled_helper_synthesizer;
    };
    struct random_synthesizer_t
        : boolean_random_synthesizer<random_term_maker_t, term_writer_t, plain_evaluator_t, definition_maker_t,
                                     name_maker> {
        using boolean_random_synthesizer<random_term_maker_t, term_writer_t, plain_evaluator_t, definition_maker_t,
                                         name_maker>::boolean_random_synthesizer;
    };
    struct candidate_collector_t : candidate_collector<synthesizer_registry> {
        using candidate_collector<synthesizer_registry>::candidate_collector;
    };
    struct model_synthesizer_t
        : model_synthesizer<example_deduplicator, candidate_collector_t, example_transposer, column_fitter,
                            size_counter_t, term_reader_t, term_writer_t, definition_maker_t> {
        using model_synthesizer<example_deduplicator, candidate_collector_t, example_transposer, column_fitter,
                                size_counter_t, term_reader_t, term_writer_t, definition_maker_t>::model_synthesizer;
    };
    struct synthesis_perturber_t
        : dag_synthesis_perturber<random_cut_maker_t, cut_reader_t, cut_row_deduplicator_t, candidate_collector_t,
                                  candidate_chooser_t, candidate_writer_t, node_cooler_t> {
        using dag_synthesis_perturber<random_cut_maker_t, cut_reader_t, cut_row_deduplicator_t, candidate_collector_t,
                                      candidate_chooser_t, candidate_writer_t, node_cooler_t>::dag_synthesis_perturber;
    };
    struct cut_copier_t : cut_copier<id_maker_t, definition_maker_t> {
        using cut_copier<id_maker_t, definition_maker_t>::cut_copier;
    };
    struct cut_extractor_t
        : dag_cut_extractor<region_finder_t, signature_finder, dag_syntax_store, evaluation_lister_t, step_counter,
                            slack_finder_t, cut_copier_t, dag_input_reader, node_writer_t, usage_redirector_t,
                            neighbourhood_warmer_t, column_unindexer_t, trace, trace, column_indexer_t> {
        using dag_cut_extractor<region_finder_t, signature_finder, dag_syntax_store, evaluation_lister_t, step_counter,
                                slack_finder_t, cut_copier_t, dag_input_reader, node_writer_t, usage_redirector_t,
                                neighbourhood_warmer_t, column_unindexer_t, trace, trace,
                                column_indexer_t>::dag_cut_extractor;
    };
    struct cut_indexer_t : cut_indexer<cut_index, cut_index, rank_spreader> {
        using cut_indexer<cut_index, cut_index, rank_spreader>::cut_indexer;
    };
    struct partner_finder_t
        : dag_partner_finder<cut_index, cut_index, dag_syntax_store, dag_node_walker, region_finder_t, signature_finder,
                             cut_copier_t, name_maker, plain_evaluator_t, bit_reader> {
        using dag_partner_finder<cut_index, cut_index, dag_syntax_store, dag_node_walker, region_finder_t,
                                 signature_finder, cut_copier_t, name_maker, plain_evaluator_t,
                                 bit_reader>::dag_partner_finder;
    };
    struct wired_call_maker_t : wired_call_maker<term_writer_t, definition_maker_t, name_maker> {
        using wired_call_maker<term_writer_t, definition_maker_t, name_maker>::wired_call_maker;
    };
    struct helper_creator_t
        : dag_helper_creator<uniform_cut_maker_t, cut_reader_t, partner_finder_t, cut_indexer_t, cut_extractor_t,
                             wired_call_maker_t, candidate_writer_t, name_maker> {
        using dag_helper_creator<uniform_cut_maker_t, cut_reader_t, partner_finder_t, cut_indexer_t, cut_extractor_t,
                                 wired_call_maker_t, candidate_writer_t, name_maker>::dag_helper_creator;
    };
    struct helper_reuser_t
        : dag_helper_reuser<dag_syntax_store, uniform_cut_maker_t, cut_reader_t, cut_row_deduplicator_t,
                            helper_synthesizer_t, gain_finder_t, candidate_writer_t> {
        using dag_helper_reuser<dag_syntax_store, uniform_cut_maker_t, cut_reader_t, cut_row_deduplicator_t,
                                helper_synthesizer_t, gain_finder_t, candidate_writer_t>::dag_helper_reuser;
    };
    struct helper_perturber_t : helper_perturber<helper_reuser_t, helper_creator_t, weighted_chooser_t> {
        using helper_perturber<helper_reuser_t, helper_creator_t, weighted_chooser_t>::helper_perturber;
    };
    struct call_inliner_t
        : dag_call_inliner<body_writer_t, dag_syntax_store, usage_redirector_t, neighbourhood_warmer_t,
                           evaluation_lister_t, record_replacer_t, step_counter, trace, trace, column_unindexer_t,
                           column_indexer_t> {
        using dag_call_inliner<body_writer_t, dag_syntax_store, usage_redirector_t, neighbourhood_warmer_t,
                               evaluation_lister_t, record_replacer_t, step_counter, trace, trace, column_unindexer_t,
                               column_indexer_t>::dag_call_inliner;
    };
    struct inlining_perturber_t
        : inlining_perturber<dag_syntax_store, dag_syntax_store, call_inliner_t, weighted_chooser_t> {
        using inlining_perturber<dag_syntax_store, dag_syntax_store, call_inliner_t, weighted_chooser_t>::inlining_perturber;
    };
    struct law_rewriter_t
        : dag_law_rewriter<dag_law_matcher, cut_reader_t, term_writer_t, definition_maker_t, name_maker,
                           dag_syntax_store, gain_finder_t> {
        using dag_law_rewriter<dag_law_matcher, cut_reader_t, term_writer_t, definition_maker_t, name_maker,
                               dag_syntax_store, gain_finder_t>::dag_law_rewriter;
    };
    struct law_applier_t
        : dag_law_applier<dag_syntax_store, dag_syntax_store, law_rewriter_t, candidate_writer_t, weighted_chooser_t> {
        using dag_law_applier<dag_syntax_store, dag_syntax_store, law_rewriter_t, candidate_writer_t,
                              weighted_chooser_t>::dag_law_applier;
    };
    struct law_perturber_t : law_perturber<law_applier_t, inlining_perturber_t, annealing_store, weighted_chooser_t> {
        using law_perturber<law_applier_t, inlining_perturber_t, annealing_store, weighted_chooser_t>::law_perturber;
    };
    struct merge_partner_finder_t : dag_merge_partner_finder<dag_column_store, dag_column_hasher, dag_column_store> {
        using dag_merge_partner_finder<dag_column_store, dag_column_hasher, dag_column_store>::dag_merge_partner_finder;
    };
    struct move_acceptor_t : dag_move_acceptor<annealing_store, weighted_chooser_t> {
        using dag_move_acceptor<annealing_store, weighted_chooser_t>::dag_move_acceptor;
    };
    struct node_merger_t
        : dag_node_merger<usage_redirector_t, neighbourhood_warmer_t, column_unindexer_t, dag_record_dropper,
                          step_counter, trace, trace> {
        using dag_node_merger<usage_redirector_t, neighbourhood_warmer_t, column_unindexer_t, dag_record_dropper,
                              step_counter, trace, trace>::dag_node_merger;
    };
    struct merge_lister_t : dag_merge_lister<merge_partner_finder_t, dag_syntax_store, dag_node_walker> {
        using dag_merge_lister<merge_partner_finder_t, dag_syntax_store, dag_node_walker>::dag_merge_lister;
    };
    struct merge_perturber_t
        : dag_merge_perturber<dag_syntax_store, dag_syntax_store, evaluation_lister_t, evaluation_picker,
                              merge_lister_t, cascade_planner_t, move_acceptor_t, node_merger_t,
                              weighted_chooser_t> {
        using dag_merge_perturber<dag_syntax_store, dag_syntax_store, evaluation_lister_t, evaluation_picker,
                                  merge_lister_t, cascade_planner_t, move_acceptor_t, node_merger_t,
                                  weighted_chooser_t>::dag_merge_perturber;
    };
    struct model_searcher_t
        : dag_model_searcher<model_indexer_t, vocabulary_store, dag_syntax_store, synthesis_perturber_t,
                             law_perturber_t, helper_perturber_t, merge_perturber_t, dag_syntax_store,
                             dag_model_printer, best_model_store, best_model_store, random_source> {
        using dag_model_searcher<model_indexer_t, vocabulary_store, dag_syntax_store, synthesis_perturber_t,
                                 law_perturber_t, helper_perturber_t, merge_perturber_t, dag_syntax_store,
                                 dag_model_printer, best_model_store, best_model_store,
                                 random_source>::dag_model_searcher;
    };

    richter_dag_manifest(const richter_dag_settings& settings);

    id_store id_store_;
    id_maker_t id_maker_;
    name_maker name_maker_;
    bit_reader bit_reader_;
    dag_tracing_evaluator tracing_evaluator_;
    definition_maker_t definition_maker_;
    primitive_maker primitive_maker_;
    definition_t and_definition_;
    definition_t or_definition_;
    definition_t xor_definition_;
    definition_t not_definition_;
    definition_t true_definition_;
    definition_t false_definition_;
    std::vector<definition_t> primitives_;
    random_source random_source_;
    weighted_chooser_t weighted_chooser_;
    odds_chooser_t odds_chooser_;
    trace trace_;
    step_counter step_counter_;
    slack_finder_t slack_finder_;
    sample_transposer sample_transposer_;
    example_transposer example_transposer_;
    column_fitter column_fitter_;
    sample_fitter sample_fitter_;
    model_tracer_t model_tracer_;
    dag_node_walker node_walker_;
    region_finder_t region_finder_;
    signature_finder signature_finder_;
    evaluation_finder evaluation_finder_;
    row_reader_t row_reader_;
    cut_reader_t cut_reader_;
    evaluation_lister_t evaluation_lister_;
    evaluation_picker evaluation_picker_;
    cycle_detector cycle_detector_;
    dag_syntax_store syntax_store_;
    expression_lister_t expression_lister_;
    expression_unlister_t expression_unlister_;
    call_indexer_t call_indexer_;
    call_unindexer_t call_unindexer_;
    dag_column_store column_store_;
    dag_column_hasher column_hasher_;
    column_indexer_t column_indexer_;
    column_unindexer_t column_unindexer_;
    node_writer_t node_writer_;
    node_freer_t node_freer_;
    usage_redirector_t usage_redirector_;
    body_writer_t body_writer_;
    neighbourhood_warmer_t neighbourhood_warmer_;
    node_cooler_t node_cooler_;
    model_indexer_t model_indexer_;
    dag_input_reader input_reader_;
    cascade_planner_t cascade_planner_;
    write_planner_t write_planner_;
    gain_finder_t gain_finder_;
    candidate_fitter_t candidate_fitter_;
    dag_record_dropper record_dropper_;
    record_replacer_t record_replacer_;
    cut_replacer_t cut_replacer_;
    candidate_writer_t candidate_writer_;
    expression_finder expression_finder_;
    size_counter_t size_counter_;
    term_writer_t term_writer_;
    plain_evaluator_t plain_evaluator_;
    subtree_reader subtree_reader_;
    term_reader_t term_reader_;
    vocabulary_store vocabulary_store_;
    random_term_maker_t random_term_maker_;
    bdd_synthesizer_t bdd_synthesizer_;
    enumerating_synthesizer_t enumerating_synthesizer_;
    rank_spreader rank_spreader_;
    wiring_drawer_t wiring_drawer_;
    helper_synthesizer_t helper_synthesizer_;
    random_synthesizer_t random_synthesizer_;
    synthesizer_eraser<bdd_synthesizer_t> bdd_eraser_;
    synthesizer_eraser<enumerating_synthesizer_t> enumerating_eraser_;
    synthesizer_eraser<helper_synthesizer_t> helper_eraser_;
    synthesizer_eraser<random_synthesizer_t> random_eraser_;
    synthesizer_registry synthesizer_registry_;
    candidate_collector_t candidate_collector_;
    example_deduplicator example_deduplicator_;
    cut_row_deduplicator_t cut_row_deduplicator_;
    model_synthesizer_t model_synthesizer_;
    annealing_store annealing_store_;
    candidate_chooser_t candidate_chooser_;
    root_chooser_t root_chooser_;
    cut_grower_t cut_grower_;
    random_cut_maker_t random_cut_maker_;
    flat_heat_store flat_heat_store_;
    uniform_root_chooser_t uniform_root_chooser_;
    uniform_cut_maker_t uniform_cut_maker_;
    synthesis_perturber_t synthesis_perturber_;
    cut_copier_t cut_copier_;
    cut_extractor_t cut_extractor_;
    cut_index cut_index_;
    cut_indexer_t cut_indexer_;
    partner_finder_t partner_finder_;
    wired_call_maker_t wired_call_maker_;
    helper_creator_t helper_creator_;
    helper_reuser_t helper_reuser_;
    helper_perturber_t helper_perturber_;
    call_inliner_t call_inliner_;
    inlining_perturber_t inlining_perturber_;
    dag_law_matcher law_matcher_;
    law_rewriter_t law_rewriter_;
    law_applier_t law_applier_;
    boolean_law_maker law_maker_;
    law_perturber_t law_perturber_;
    merge_partner_finder_t merge_partner_finder_;
    move_acceptor_t move_acceptor_;
    node_merger_t node_merger_;
    merge_lister_t merge_lister_;
    merge_perturber_t merge_perturber_;
    dag_model_printer model_printer_;
    best_model_store best_model_store_;
    model_searcher_t model_searcher_;
    accuracy_measurer<sample_transposer, bit_reader> accuracy_measurer_;
};

#endif
