#ifndef RICHTER_MANIFEST_HPP
#define RICHTER_MANIFEST_HPP

#include <cstdint>
#include <memory>
#include <vector>
#include "infrastructure/accuracy_measurer.hpp"
#include "infrastructure/best_model_store.hpp"
#include "infrastructure/boolean_and_callable.hpp"
#include "infrastructure/boolean_constant_callable.hpp"
#include "infrastructure/boolean_not_callable.hpp"
#include "infrastructure/boolean_or_callable.hpp"
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_collector.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/candidate_writer.hpp"
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_finder.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_sampler.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/example_deduplicator.hpp"
#include "infrastructure/example_fitter.hpp"
#include "infrastructure/exhaustive_stopper.hpp"
#include "infrastructure/expression_finder.hpp"
#include "infrastructure/extraction_perturber.hpp"
#include "infrastructure/gain_finder.hpp"
#include "infrastructure/helper_finder.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/model_printer.hpp"
#include "infrastructure/model_searcher.hpp"
#include "infrastructure/model_synthesizer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/move_acceptor.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/random_term_maker.hpp"
#include "infrastructure/record_extractor.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/reducer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/rewrite_collector.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/single_call_inliner.hpp"
#include "infrastructure/size_counter.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/step_finder.hpp"
#include "infrastructure/synthesizer_eraser.hpp"
#include "infrastructure/synthesizer_registry.hpp"
#include "infrastructure/synthesis_perturber.hpp"
#include "infrastructure/syntax_extractor.hpp"
#include "infrastructure/syntax_inliner.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/term_perturber.hpp"
#include "infrastructure/term_reader.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "synthesizers/boolean_dnf_synthesizer.hpp"
#include "synthesizers/boolean_enumerating_synthesizer.hpp"
#include "synthesizers/boolean_helper_synthesizer.hpp"

// The Richter solver over bits: the core's cut replacement and perturb-and-simplify search, with `and`, `or`, `not`,
// `true` and `false` as the primitives. The start model is the smallest that the registered synthesizers propose for
// each output bit; the synthesizers are the DNF, the enumerator and the helper reuser, and every cut asks the same
// ones. Constituents are declared in dependency order.
struct richter_manifest {
    using definition_t = std::shared_ptr<const function_definition>;

    struct definition_maker_t : definition_maker<tracing_evaluator> {
        using definition_maker<tracing_evaluator>::definition_maker;
    };
    struct slack_finder_t : slack_finder<trace, step_counter> {
        using slack_finder<trace, step_counter>::slack_finder;
    };
    struct model_tracer_t : model_tracer<sample_fitter, trace, trace> {
        using model_tracer<sample_fitter, trace, trace>::model_tracer;
    };
    struct row_reader_t : row_reader<step_counter> {
        using row_reader<step_counter>::row_reader;
    };
    struct cut_reader_t : cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t> {
        using cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t>::cut_reader;
    };
    struct candidate_fitter_t
        : candidate_fitter<cycle_detector, slack_finder_t, example_fitter, evaluation_finder, row_reader_t> {
        using candidate_fitter<cycle_detector, slack_finder_t, example_fitter, evaluation_finder,
                               row_reader_t>::candidate_fitter;
    };
    struct syntax_replacer_t : syntax_replacer<id_maker, node_replacer> {
        using syntax_replacer<id_maker, node_replacer>::syntax_replacer;
    };
    struct cut_replacer_t : cut_replacer<syntax_replacer_t, record_replacer> {
        using cut_replacer<syntax_replacer_t, record_replacer>::cut_replacer;
    };
    struct syntax_inliner_t : syntax_inliner<id_maker, node_replacer> {
        using syntax_inliner<id_maker, node_replacer>::syntax_inliner;
    };
    struct call_inliner_t : call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner> {
        using call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner>::call_inliner;
    };
    struct size_counter_t : size_counter<expression_finder> {
        using size_counter<expression_finder>::size_counter;
    };
    struct cut_finder_t : cut_finder<expression_finder> {
        using cut_finder<expression_finder>::cut_finder;
    };
    struct gain_finder_t : gain_finder<expression_finder> {
        using gain_finder<expression_finder>::gain_finder;
    };
    struct term_writer_t : term_writer<id_maker> {
        using term_writer<id_maker>::term_writer;
    };
    struct dnf_synthesizer_t : boolean_dnf_synthesizer<term_writer_t, definition_maker_t, name_maker> {
        using boolean_dnf_synthesizer<term_writer_t, definition_maker_t, name_maker>::boolean_dnf_synthesizer;
    };
    struct enumerating_synthesizer_t
        : boolean_enumerating_synthesizer<vocabulary_store, term_writer_t, definition_maker_t, name_maker> {
        using boolean_enumerating_synthesizer<vocabulary_store, term_writer_t, definition_maker_t,
                                              name_maker>::boolean_enumerating_synthesizer;
    };
    struct helper_synthesizer_t
        : boolean_helper_synthesizer<vocabulary_store, term_writer_t, definition_maker_t, name_maker> {
        using boolean_helper_synthesizer<vocabulary_store, term_writer_t, definition_maker_t,
                                         name_maker>::boolean_helper_synthesizer;
    };
    struct candidate_collector_t : candidate_collector<synthesizer_registry> {
        using candidate_collector<synthesizer_registry>::candidate_collector;
    };
    struct rewrite_collector_t : rewrite_collector<> {
        using rewrite_collector<>::rewrite_collector;
    };
    struct cut_sampler_t : cut_sampler<cut_finder_t, random_source> {
        using cut_sampler<cut_finder_t, random_source>::cut_sampler;
    };
    struct step_finder_t : step_finder<cut_sampler_t, cut_reader_t, example_deduplicator, candidate_collector_t,
                                       rewrite_collector_t, gain_finder_t, candidate_fitter_t, exhaustive_stopper> {
        using step_finder<cut_sampler_t, cut_reader_t, example_deduplicator, candidate_collector_t,
                          rewrite_collector_t, gain_finder_t, candidate_fitter_t, exhaustive_stopper>::step_finder;
    };
    struct reducer_t : reducer<step_finder_t, cut_replacer_t, call_inliner_t> {
        using reducer<step_finder_t, cut_replacer_t, call_inliner_t>::reducer;
    };
    struct model_synthesizer_t : model_synthesizer<example_deduplicator, candidate_collector_t, example_fitter,
                                                   size_counter_t, term_reader, term_writer_t, definition_maker_t> {
        using model_synthesizer<example_deduplicator, candidate_collector_t, example_fitter, size_counter_t,
                                term_reader, term_writer_t, definition_maker_t>::model_synthesizer;
    };
    struct random_term_maker_t : random_term_maker<vocabulary_store, random_source> {
        using random_term_maker<vocabulary_store, random_source>::random_term_maker;
    };
    struct move_acceptor_t : move_acceptor<random_source> {
        using move_acceptor<random_source>::move_acceptor;
    };
    struct candidate_writer_t
        : candidate_writer<gain_finder_t, move_acceptor_t, candidate_fitter_t, cut_replacer_t, call_inliner_t> {
        using candidate_writer<gain_finder_t, move_acceptor_t, candidate_fitter_t, cut_replacer_t,
                               call_inliner_t>::candidate_writer;
    };
    struct term_perturber_t : term_perturber<cut_finder_t, cut_reader_t, random_term_maker_t, term_writer_t,
                                             definition_maker_t, candidate_writer_t, random_source> {
        using term_perturber<cut_finder_t, cut_reader_t, random_term_maker_t, term_writer_t, definition_maker_t,
                             candidate_writer_t, random_source>::term_perturber;
    };
    struct synthesis_perturber_t : synthesis_perturber<cut_finder_t, cut_reader_t, example_deduplicator,
                                                       candidate_collector_t, candidate_writer_t, random_source> {
        using synthesis_perturber<cut_finder_t, cut_reader_t, example_deduplicator, candidate_collector_t,
                                  candidate_writer_t, random_source>::synthesis_perturber;
    };
    struct record_extractor_t : record_extractor<record_replacer> {
        using record_extractor<record_replacer>::record_extractor;
    };
    struct syntax_extractor_t : syntax_extractor<id_maker, definition_maker_t, syntax_replacer_t> {
        using syntax_extractor<id_maker, definition_maker_t, syntax_replacer_t>::syntax_extractor;
    };
    struct cut_extractor_t : cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t,
                                           slack_finder_t, syntax_extractor_t, record_extractor_t> {
        using cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t, slack_finder_t,
                            syntax_extractor_t, record_extractor_t>::cut_extractor;
    };
    struct extraction_perturber_t
        : extraction_perturber<cut_finder_t, region_finder, signature_finder, move_acceptor_t, cut_extractor_t,
                               name_maker, random_source> {
        using extraction_perturber<cut_finder_t, region_finder, signature_finder, move_acceptor_t, cut_extractor_t,
                                   name_maker, random_source>::extraction_perturber;
    };
    struct single_call_inliner_t : single_call_inliner<helper_finder, call_inliner_t> {
        using single_call_inliner<helper_finder, call_inliner_t>::single_call_inliner;
    };
    struct model_searcher_t
        : model_searcher<vocabulary_store, helper_finder, term_perturber_t, synthesis_perturber_t,
                         extraction_perturber_t, reducer_t, single_call_inliner_t, size_counter_t, model_printer,
                         best_model_store, best_model_store, random_source> {
        using model_searcher<vocabulary_store, helper_finder, term_perturber_t, synthesis_perturber_t,
                             extraction_perturber_t, reducer_t, single_call_inliner_t, size_counter_t, model_printer,
                             best_model_store, best_model_store, random_source>::model_searcher;
    };

    richter_manifest(uint64_t seed);

    id_maker id_maker_;
    name_maker name_maker_;
    tracing_evaluator tracing_evaluator_;
    definition_maker_t definition_maker_;
    primitive_maker primitive_maker_;
    definition_t and_definition_;
    definition_t or_definition_;
    definition_t not_definition_;
    definition_t true_definition_;
    definition_t false_definition_;
    std::vector<definition_t> primitives_;
    trace trace_;
    step_counter step_counter_;
    slack_finder_t slack_finder_;
    example_fitter example_fitter_;
    sample_fitter sample_fitter_;
    model_tracer_t model_tracer_;
    region_finder region_finder_;
    signature_finder signature_finder_;
    evaluation_finder evaluation_finder_;
    row_reader_t row_reader_;
    cut_reader_t cut_reader_;
    cycle_detector cycle_detector_;
    candidate_fitter_t candidate_fitter_;
    node_replacer node_replacer_;
    syntax_replacer_t syntax_replacer_;
    record_replacer record_replacer_;
    cut_replacer_t cut_replacer_;
    syntax_inliner_t syntax_inliner_;
    record_inliner record_inliner_;
    call_inliner_t call_inliner_;
    expression_finder expression_finder_;
    size_counter_t size_counter_;
    cut_finder_t cut_finder_;
    gain_finder_t gain_finder_;
    term_writer_t term_writer_;
    term_reader term_reader_;
    vocabulary_store vocabulary_store_;
    dnf_synthesizer_t dnf_synthesizer_;
    enumerating_synthesizer_t enumerating_synthesizer_;
    helper_synthesizer_t helper_synthesizer_;
    synthesizer_eraser<dnf_synthesizer_t> dnf_eraser_;
    synthesizer_eraser<enumerating_synthesizer_t> enumerating_eraser_;
    synthesizer_eraser<helper_synthesizer_t> helper_eraser_;
    synthesizer_registry synthesizer_registry_;
    candidate_collector_t candidate_collector_;
    example_deduplicator example_deduplicator_;
    rewrite_collector_t rewrite_collector_;
    exhaustive_stopper exhaustive_stopper_;
    random_source random_source_;
    cut_sampler_t cut_sampler_;
    step_finder_t step_finder_;
    reducer_t reducer_;
    model_synthesizer_t model_synthesizer_;
    random_term_maker_t random_term_maker_;
    move_acceptor_t move_acceptor_;
    candidate_writer_t candidate_writer_;
    term_perturber_t term_perturber_;
    synthesis_perturber_t synthesis_perturber_;
    record_extractor_t record_extractor_;
    syntax_extractor_t syntax_extractor_;
    cut_extractor_t cut_extractor_;
    extraction_perturber_t extraction_perturber_;
    helper_finder helper_finder_;
    single_call_inliner_t single_call_inliner_;
    model_printer model_printer_;
    best_model_store best_model_store_;
    model_searcher_t model_searcher_;
    accuracy_measurer accuracy_measurer_;
};

#endif
