#include "value_objects/richter_milne_manifest.hpp"

richter_milne_manifest::richter_milne_manifest(const richter_gutenberg_settings& settings)
    : kanamori_(settings)
    , column_joiner_()
    , informative_wire_weigher_()
    , informative_wire_ranker_(informative_wire_weigher_)
    , minimum_reduct_finder_()
    , minimum_wire_proposer_(column_joiner_, informative_wire_ranker_, minimum_reduct_finder_,
                             k_core_default_max_wire_set_size,
                             k_core_default_wire_pool_size, k_core_default_max_wire_set_tries)
    , minimum_eraser_() {}
