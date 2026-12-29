#include "value_objects/richter_oldham_manifest.hpp"

richter_oldham_manifest::richter_oldham_manifest(const richter_oldham_settings& settings)
    : mallet_(settings.mallet)
    , column_joiner_()
    , informative_wire_weigher_()
    , informative_wire_ranker_(informative_wire_weigher_)
    , minimum_reduct_finder_()
    , minimum_wire_proposer_(column_joiner_, informative_wire_ranker_, minimum_reduct_finder_,
                             settings.max_wire_set_size, settings.wire_pool_size, settings.max_wire_set_tries)
    , minimum_eraser_() {}
