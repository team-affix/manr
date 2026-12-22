#include "value_objects/richter_omori_manifest.hpp"

richter_omori_manifest::richter_omori_manifest(const richter_gutenberg_settings& settings)
    : kanamori_(settings)
    , minimum_reduct_finder_()
    , expression_column_evaluator_()
    , wire_graph_writer_(kanamori_.gutenberg_.dag_.id_maker_)
    , constructive_model_synthesizer_(
          kanamori_.gutenberg_.dag_.example_deduplicator_, kanamori_.gutenberg_.dag_.candidate_collector_,
          kanamori_.gutenberg_.dag_.example_transposer_, kanamori_.gutenberg_.dag_.column_fitter_,
          kanamori_.gutenberg_.dag_.size_counter_, minimum_reduct_finder_, expression_column_evaluator_,
          wire_graph_writer_, kanamori_.gutenberg_.dag_.definition_maker_) {}
