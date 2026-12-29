#ifndef RICHTER_TABLED_MANIFEST_HPP
#define RICHTER_TABLED_MANIFEST_HPP

#include <cstdint>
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
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_chooser.hpp"
#include "infrastructure/candidate_collector.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/candidate_writer.hpp"
#include "infrastructure/column_fitter.hpp"
#include "infrastructure/column_transposer.hpp"
#include "infrastructure/cut_copier.hpp"
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_index.hpp"
#include "infrastructure/cut_indexer.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/example_deduplicator.hpp"
#include "infrastructure/example_transposer.hpp"
#include "infrastructure/expression_finder.hpp"
#include "infrastructure/flat_heat_store.hpp"
#include "infrastructure/gain_finder.hpp"
#include "infrastructure/helper_creator.hpp"
#include "infrastructure/helper_perturber.hpp"
#include "infrastructure/helper_reuser.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/inlining_perturber.hpp"
#include "infrastructure/law_applier.hpp"
#include "infrastructure/law_matcher.hpp"
#include "infrastructure/law_perturber.hpp"
#include "infrastructure/model_indexer.hpp"
#include "infrastructure/model_printer.hpp"
#include "infrastructure/model_searcher.hpp"
#include "infrastructure/model_synthesizer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/neighbourhood_warmer.hpp"
#include "infrastructure/node_cooler.hpp"
#include "infrastructure/node_indexer.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_unindexer.hpp"
#include "infrastructure/partner_finder.hpp"
#include "infrastructure/plain_evaluator.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/random_cut_maker.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/random_term_maker.hpp"
#include "infrastructure/rank_spreader.hpp"
#include "infrastructure/reach_store.hpp"
#include "infrastructure/record_extractor.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/sample_transposer.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/size_counter.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/subtree_reader.hpp"
#include "infrastructure/syntax_extractor.hpp"
#include "infrastructure/syntax_inliner.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/synthesis_perturber.hpp"
#include "infrastructure/synthesizer_eraser.hpp"
#include "infrastructure/synthesizer_registry.hpp"
#include "infrastructure/term_reader.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "infrastructure/weighted_chooser.hpp"
#include "infrastructure/wired_call_maker.hpp"
#include "infrastructure/wiring_drawer.hpp"
#include "rules/boolean_law_maker.hpp"
#include "synthesizers/boolean_bdd_synthesizer.hpp"
#include "synthesizers/boolean_enumerating_synthesizer.hpp"
#include "synthesizers/boolean_tabled_helper_synthesizer.hpp"
#include "synthesizers/boolean_random_synthesizer.hpp"
#include "value_objects/richter_settings.hpp"

// The Richter solver over bits with tabled helper reuse: the plain solver, its helper reuser fitting a helper by
// looking each row up in the helper's truth table instead of calling it on the rows for every wiring, so it proposes
// the same calls, sooner. The core's cut replacement and random search over one model, with `and`, `or`, `not`,
// `true` and `false` as the primitives and the laws of Boolean algebra. The start model is the smallest that the
// registered synthesizers propose for each output bit; the synthesizers are the decision tree (first, so it wins a
// tie), the enumerator, the tabled helper reuser and the random one, and every cut asks the same ones. Constituents
// are declared in dependency order.
struct richter_tabled_manifest {
    struct id_maker_t : id_maker<id_store, id_store> {
        using id_maker<id_store, id_store>::id_maker;
    };
    struct wiring_drawer_t : wiring_drawer<rank_spreader> {
        using wiring_drawer<rank_spreader>::wiring_drawer;
    };
    using definition_t = std::shared_ptr<const function_definition>;

    struct definition_maker_t : definition_maker<tracing_evaluator> {
        using definition_maker<tracing_evaluator>::definition_maker;
    };
    struct plain_evaluator_t : plain_evaluator<bit_reader> {
        using plain_evaluator<bit_reader>::plain_evaluator;
    };
    struct column_transposer_t : column_transposer<bit_reader> {
        using column_transposer<bit_reader>::column_transposer;
    };
    struct slack_finder_t : slack_finder<trace, trace, step_counter> {
        using slack_finder<trace, trace, step_counter>::slack_finder;
    };
    struct model_tracer_t : model_tracer<sample_transposer, sample_fitter, trace, trace> {
        using model_tracer<sample_transposer, sample_fitter, trace, trace>::model_tracer;
    };
    struct row_reader_t : row_reader<step_counter> {
        using row_reader<step_counter>::row_reader;
    };
    struct cut_reader_t : cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t> {
        using cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t>::cut_reader;
    };
    struct candidate_fitter_t
        : candidate_fitter<cycle_detector, slack_finder_t, column_fitter, evaluation_finder, row_reader_t> {
        using candidate_fitter<cycle_detector, slack_finder_t, column_fitter, evaluation_finder,
                               row_reader_t>::candidate_fitter;
    };
    struct node_replacer_t : node_replacer<reach_store, reach_store, reach_store> {
        using node_replacer<reach_store, reach_store, reach_store>::node_replacer;
    };
    struct neighbourhood_warmer_t : neighbourhood_warmer<reach_store, reach_store, reach_store> {
        using neighbourhood_warmer<reach_store, reach_store, reach_store>::neighbourhood_warmer;
    };
    struct node_cooler_t : node_cooler<reach_store, reach_store> {
        using node_cooler<reach_store, reach_store>::node_cooler;
    };
    struct node_indexer_t : node_indexer<reach_store, reach_store, reach_store, reach_store, reach_store> {
        using node_indexer<reach_store, reach_store, reach_store, reach_store, reach_store>::node_indexer;
    };
    struct node_unindexer_t : node_unindexer<reach_store, reach_store, reach_store, reach_store, reach_store> {
        using node_unindexer<reach_store, reach_store, reach_store, reach_store, reach_store>::node_unindexer;
    };
    struct model_indexer_t : model_indexer<reach_store, node_indexer_t> {
        using model_indexer<reach_store, node_indexer_t>::model_indexer;
    };
    struct syntax_replacer_t
        : syntax_replacer<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t, neighbourhood_warmer_t> {
        using syntax_replacer<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t,
                              neighbourhood_warmer_t>::syntax_replacer;
    };
    struct cut_replacer_t : cut_replacer<syntax_replacer_t, record_replacer, step_counter, trace, trace> {
        using cut_replacer<syntax_replacer_t, record_replacer, step_counter, trace, trace>::cut_replacer;
    };
    struct syntax_inliner_t
        : syntax_inliner<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t, neighbourhood_warmer_t> {
        using syntax_inliner<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t,
                             neighbourhood_warmer_t>::syntax_inliner;
    };
    struct call_inliner_t
        : call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner, step_counter, trace, trace> {
        using call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner, step_counter, trace,
                           trace>::call_inliner;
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
    struct candidate_writer_t
        : candidate_writer<candidate_fitter_t, cut_replacer_t, call_inliner_t> {
        using candidate_writer<candidate_fitter_t, cut_replacer_t, call_inliner_t>::candidate_writer;
    };
    struct gain_finder_t : gain_finder<reach_store> {
        using gain_finder<reach_store>::gain_finder;
    };
    struct candidate_chooser_t : candidate_chooser<gain_finder_t, annealing_store, random_source> {
        using candidate_chooser<gain_finder_t, annealing_store, random_source>::candidate_chooser;
    };
    struct random_cut_maker_t : random_cut_maker<reach_store, reach_store, reach_store, random_source> {
        using random_cut_maker<reach_store, reach_store, reach_store, random_source>::random_cut_maker;
    };
    struct uniform_cut_maker_t : random_cut_maker<reach_store, reach_store, flat_heat_store, random_source> {
        using random_cut_maker<reach_store, reach_store, flat_heat_store, random_source>::random_cut_maker;
    };
    struct synthesis_perturber_t
        : synthesis_perturber<random_cut_maker_t, cut_reader_t, column_transposer_t, example_deduplicator,
                              candidate_collector_t, candidate_chooser_t, candidate_writer_t, node_cooler_t> {
        using synthesis_perturber<random_cut_maker_t, cut_reader_t, column_transposer_t, example_deduplicator,
                                  candidate_collector_t, candidate_chooser_t, candidate_writer_t,
                                  node_cooler_t>::synthesis_perturber;
    };
    struct record_extractor_t : record_extractor<record_replacer> {
        using record_extractor<record_replacer>::record_extractor;
    };
    struct cut_copier_t : cut_copier<id_maker_t, definition_maker_t> {
        using cut_copier<id_maker_t, definition_maker_t>::cut_copier;
    };
    struct syntax_extractor_t : syntax_extractor<cut_copier_t, syntax_replacer_t> {
        using syntax_extractor<cut_copier_t, syntax_replacer_t>::syntax_extractor;
    };
    struct cut_extractor_t : cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t,
                                           slack_finder_t, syntax_extractor_t, record_extractor_t, trace, trace> {
        using cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t, slack_finder_t,
                            syntax_extractor_t, record_extractor_t, trace, trace>::cut_extractor;
    };
    struct cut_indexer_t : cut_indexer<cut_index, cut_index, rank_spreader> {
        using cut_indexer<cut_index, cut_index, rank_spreader>::cut_indexer;
    };
    struct partner_finder_t : partner_finder<cut_index, cut_index, reach_store, region_finder, signature_finder,
                                             cut_copier_t, name_maker> {
        using partner_finder<cut_index, cut_index, reach_store, region_finder, signature_finder, cut_copier_t,
                             name_maker>::partner_finder;
    };
    struct wired_call_maker_t : wired_call_maker<term_writer_t, definition_maker_t, name_maker> {
        using wired_call_maker<term_writer_t, definition_maker_t, name_maker>::wired_call_maker;
    };
    struct helper_creator_t
        : helper_creator<uniform_cut_maker_t, cut_reader_t, partner_finder_t, cut_indexer_t, cut_extractor_t,
                         wired_call_maker_t, candidate_writer_t, name_maker> {
        using helper_creator<uniform_cut_maker_t, cut_reader_t, partner_finder_t, cut_indexer_t, cut_extractor_t,
                             wired_call_maker_t, candidate_writer_t, name_maker>::helper_creator;
    };
    struct helper_reuser_t
        : helper_reuser<reach_store, uniform_cut_maker_t, cut_reader_t, column_transposer_t, example_deduplicator,
                        helper_synthesizer_t, gain_finder_t, candidate_writer_t> {
        using helper_reuser<reach_store, uniform_cut_maker_t, cut_reader_t, column_transposer_t, example_deduplicator,
                            helper_synthesizer_t, gain_finder_t, candidate_writer_t>::helper_reuser;
    };
    struct weighted_chooser_t : weighted_chooser<random_source> {
        using weighted_chooser<random_source>::weighted_chooser;
    };
    struct helper_perturber_t : helper_perturber<helper_reuser_t, helper_creator_t, weighted_chooser_t> {
        using helper_perturber<helper_reuser_t, helper_creator_t, weighted_chooser_t>::helper_perturber;
    };
    struct inlining_perturber_t : inlining_perturber<reach_store, reach_store, call_inliner_t, weighted_chooser_t> {
        using inlining_perturber<reach_store, reach_store, call_inliner_t, weighted_chooser_t>::inlining_perturber;
    };
    struct law_matcher_t : law_matcher<subtree_reader> {
        using law_matcher<subtree_reader>::law_matcher;
    };
    struct law_applier_t
        : law_applier<reach_store, reach_store, law_matcher_t, cut_reader_t, term_writer_t, definition_maker_t,
                      name_maker, gain_finder_t, candidate_writer_t, random_source> {
        using law_applier<reach_store, reach_store, law_matcher_t, cut_reader_t, term_writer_t, definition_maker_t,
                          name_maker, gain_finder_t, candidate_writer_t, random_source>::law_applier;
    };
    struct law_perturber_t : law_perturber<law_applier_t, inlining_perturber_t, annealing_store, weighted_chooser_t> {
        using law_perturber<law_applier_t, inlining_perturber_t, annealing_store, weighted_chooser_t>::law_perturber;
    };
    struct model_searcher_t
        : model_searcher<model_indexer_t, vocabulary_store, reach_store, synthesis_perturber_t, law_perturber_t,
                         helper_perturber_t, reach_store, model_printer, best_model_store, best_model_store,
                         random_source> {
        using model_searcher<model_indexer_t, vocabulary_store, reach_store, synthesis_perturber_t, law_perturber_t,
                             helper_perturber_t, reach_store, model_printer, best_model_store, best_model_store,
                             random_source>::model_searcher;
    };

    richter_tabled_manifest(const richter_settings& settings);

    id_store id_store_;
    id_maker_t id_maker_;
    name_maker name_maker_;
    bit_reader bit_reader_;
    tracing_evaluator tracing_evaluator_;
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
    trace trace_;
    step_counter step_counter_;
    slack_finder_t slack_finder_;
    sample_transposer sample_transposer_;
    example_transposer example_transposer_;
    column_transposer_t column_transposer_;
    column_fitter column_fitter_;
    sample_fitter sample_fitter_;
    model_tracer_t model_tracer_;
    region_finder region_finder_;
    signature_finder signature_finder_;
    evaluation_finder evaluation_finder_;
    row_reader_t row_reader_;
    cut_reader_t cut_reader_;
    cycle_detector cycle_detector_;
    candidate_fitter_t candidate_fitter_;
    reach_store reach_store_;
    node_replacer_t node_replacer_;
    neighbourhood_warmer_t neighbourhood_warmer_;
    node_cooler_t node_cooler_;
    node_indexer_t node_indexer_;
    node_unindexer_t node_unindexer_;
    model_indexer_t model_indexer_;
    syntax_replacer_t syntax_replacer_;
    record_replacer record_replacer_;
    cut_replacer_t cut_replacer_;
    syntax_inliner_t syntax_inliner_;
    record_inliner record_inliner_;
    call_inliner_t call_inliner_;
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
    model_synthesizer_t model_synthesizer_;
    candidate_writer_t candidate_writer_;
    gain_finder_t gain_finder_;
    annealing_store annealing_store_;
    candidate_chooser_t candidate_chooser_;
    random_cut_maker_t random_cut_maker_;
    flat_heat_store flat_heat_store_;
    uniform_cut_maker_t uniform_cut_maker_;
    synthesis_perturber_t synthesis_perturber_;
    record_extractor_t record_extractor_;
    cut_copier_t cut_copier_;
    syntax_extractor_t syntax_extractor_;
    cut_extractor_t cut_extractor_;
    cut_index cut_index_;
    cut_indexer_t cut_indexer_;
    partner_finder_t partner_finder_;
    wired_call_maker_t wired_call_maker_;
    helper_creator_t helper_creator_;
    helper_reuser_t helper_reuser_;
    helper_perturber_t helper_perturber_;
    inlining_perturber_t inlining_perturber_;
    law_matcher_t law_matcher_;
    law_applier_t law_applier_;
    boolean_law_maker law_maker_;
    law_perturber_t law_perturber_;
    model_printer model_printer_;
    best_model_store best_model_store_;
    model_searcher_t model_searcher_;
    accuracy_measurer<sample_transposer, bit_reader> accuracy_measurer_;
};

#endif
