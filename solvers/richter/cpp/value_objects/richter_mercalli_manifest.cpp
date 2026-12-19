#include "value_objects/richter_mercalli_manifest.hpp"

richter_mercalli_manifest::richter_mercalli_manifest(const richter_mercalli_settings& settings)
    : dag_(settings.dag)
    , gate_store_()
    , decomposing_synthesizer_(dag_.bdd_synthesizer_, dag_.term_reader_, dag_.term_writer_, dag_.definition_maker_,
                               dag_.name_maker_, dag_.random_source_, gate_store_, gate_store_,
                               settings.max_splits, settings.max_decompositions)
    , decomposing_eraser_() {}
