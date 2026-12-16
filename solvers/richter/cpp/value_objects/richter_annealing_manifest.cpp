#include "value_objects/richter_annealing_manifest.hpp"

richter_annealing_manifest::richter_annealing_manifest(const richter_annealing_settings& settings)
    : richter_(settings.richter)
    , annealing_scheduler_(richter_.annealing_store_, richter_.annealing_store_, settings.richter.temperature,
                           settings.hot_temperature, settings.richter.growing_law_permille,
                           settings.hot_growing_law_permille, settings.hot_moves, settings.cooling_moves,
                           settings.decay_permille)
    , annealing_searcher_(annealing_scheduler_, richter_.model_searcher_) {}
