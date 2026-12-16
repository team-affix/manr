#ifndef RICHTER_ANNEALING_MANIFEST_HPP
#define RICHTER_ANNEALING_MANIFEST_HPP

#include "infrastructure/annealing_scheduler.hpp"
#include "infrastructure/annealing_searcher.hpp"
#include "infrastructure/annealing_store.hpp"
#include "value_objects/richter_annealing_settings.hpp"
#include "value_objects/richter_manifest.hpp"

// The Richter solver over bits on an annealing schedule: the plain solver, searched one move at a time with its
// temperature and growing laws' share set before each move by the schedule, so it is shaken hot and settles cold in
// cycles. Constituents are declared in dependency order.
struct richter_annealing_manifest {
    struct annealing_scheduler_t : annealing_scheduler<annealing_store, annealing_store> {
        using annealing_scheduler<annealing_store, annealing_store>::annealing_scheduler;
    };
    struct annealing_searcher_t : annealing_searcher<annealing_scheduler_t, richter_manifest::model_searcher_t> {
        using annealing_searcher<annealing_scheduler_t, richter_manifest::model_searcher_t>::annealing_searcher;
    };

    richter_annealing_manifest(const richter_annealing_settings& settings);

    richter_manifest richter_;
    annealing_scheduler_t annealing_scheduler_;
    annealing_searcher_t annealing_searcher_;
};

#endif
