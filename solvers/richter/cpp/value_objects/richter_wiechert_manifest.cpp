#include "value_objects/richter_wiechert_manifest.hpp"

richter_wiechert_manifest::richter_wiechert_manifest(const richter_wiechert_settings& settings)
    : kanamori_(settings.gutenberg)
    , annealing_scheduler_(kanamori_.gutenberg_.dag_.annealing_store_, kanamori_.gutenberg_.dag_.annealing_store_,
                           settings.gutenberg.dag.richter.temperature, settings.hot_temperature,
                           settings.gutenberg.dag.richter.growing_law_permille, settings.hot_growing_law_permille,
                           settings.hot_moves, settings.cooling_moves, settings.decay_permille)
    , annealing_searcher_(annealing_scheduler_, kanamori_.model_searcher_) {}
