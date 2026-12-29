#include "value_objects/richter_lehmann_manifest.hpp"

richter_lehmann_manifest::richter_lehmann_manifest(const richter_gutenberg_settings& settings)
    : kanamori_(settings)
    , column_joiner_()
    , newest_wire_ranker_()
    , minimum_reduct_finder_()
    , minimum_wire_proposer_(column_joiner_, newest_wire_ranker_, minimum_reduct_finder_,
                             k_core_default_max_wire_set_size, k_core_default_wire_pool_size,
                             k_core_default_max_wire_set_tries)
    , minimum_eraser_() {}
