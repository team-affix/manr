#ifndef RICHTER_WIECHERT_MANIFEST_HPP
#define RICHTER_WIECHERT_MANIFEST_HPP

#include "infrastructure/annealing_scheduler.hpp"
#include "infrastructure/annealing_searcher.hpp"
#include "value_objects/richter_kanamori_manifest.hpp"
#include "value_objects/richter_wiechert_settings.hpp"

// Wiechert: Kanamori, unchanged, searched on an annealing schedule: each cycle moves hot for a while, so the model is
// shaken out of where it sits, then cools to the cold temperature, where a move that adds nodes is seldom taken, so
// the model settles into a smaller one; later cycles are less hot. Kanamori moves at one temperature throughout.
// Constituents are declared in dependency order.
struct richter_wiechert_manifest {
    struct annealing_scheduler_t : annealing_scheduler<annealing_store, annealing_store> {
        using annealing_scheduler<annealing_store, annealing_store>::annealing_scheduler;
    };
    struct annealing_searcher_t
        : annealing_searcher<annealing_scheduler_t, richter_kanamori_manifest::model_searcher_t> {
        using annealing_searcher<annealing_scheduler_t,
                                 richter_kanamori_manifest::model_searcher_t>::annealing_searcher;
    };

    richter_wiechert_manifest(const richter_wiechert_settings& settings);

    richter_kanamori_manifest kanamori_;
    annealing_scheduler_t annealing_scheduler_;
    annealing_searcher_t annealing_searcher_;
};

#endif
