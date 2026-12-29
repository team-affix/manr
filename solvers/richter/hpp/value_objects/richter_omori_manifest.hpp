#ifndef RICHTER_OMORI_MANIFEST_HPP
#define RICHTER_OMORI_MANIFEST_HPP

#include "infrastructure/minimum_reduct_finder.hpp"
#include "infrastructure/constructive_model_synthesizer.hpp"
#include "infrastructure/example_deduplicator.hpp"
#include "infrastructure/example_transposer.hpp"
#include "infrastructure/column_fitter.hpp"
#include "infrastructure/expression_column_evaluator.hpp"
#include "infrastructure/wire_graph_writer.hpp"
#include "value_objects/richter_gutenberg_settings.hpp"
#include "value_objects/richter_kanamori_manifest.hpp"

// Omori: Kanamori, unchanged, beside a start model built constructively: one output at a time, easiest first, each
// from a reduct of the inputs and the nodes built before it, so that later outputs reuse what earlier ones compute.
// The search is Kanamori's own. Constituents are declared in dependency order.
struct richter_omori_manifest {
    struct wire_graph_writer_t : wire_graph_writer<richter_dag_manifest::id_maker_t> {
        using wire_graph_writer<richter_dag_manifest::id_maker_t>::wire_graph_writer;
    };
    struct constructive_model_synthesizer_t
        : constructive_model_synthesizer<example_deduplicator, richter_dag_manifest::candidate_collector_t,
                                         example_transposer, column_fitter, richter_dag_manifest::size_counter_t,
                                         minimum_reduct_finder, expression_column_evaluator, wire_graph_writer_t,
                                         richter_dag_manifest::definition_maker_t> {
        using constructive_model_synthesizer<example_deduplicator, richter_dag_manifest::candidate_collector_t,
                                             example_transposer, column_fitter, richter_dag_manifest::size_counter_t,
                                             minimum_reduct_finder, expression_column_evaluator, wire_graph_writer_t,
                                             richter_dag_manifest::definition_maker_t>::constructive_model_synthesizer;
    };

    richter_omori_manifest(const richter_gutenberg_settings& settings);

    richter_kanamori_manifest kanamori_;
    minimum_reduct_finder minimum_reduct_finder_;
    expression_column_evaluator expression_column_evaluator_;
    wire_graph_writer_t wire_graph_writer_;
    constructive_model_synthesizer_t constructive_model_synthesizer_;
};

#endif
