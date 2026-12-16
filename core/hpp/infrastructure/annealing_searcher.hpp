#ifndef ANNEALING_SEARCHER_HPP
#define ANNEALING_SEARCHER_HPP

#include <cstddef>
#include "value_objects/function_definition.hpp"

// Searches a model one move at a time, setting how freely it moves before each by the move's place in the schedule,
// counted across every call.
template<typename ISchedule, typename ISearchModel>
struct annealing_searcher {
    annealing_searcher(ISchedule& schedule, ISearchModel& search_model);
    void search_model(const function_definition& model, size_t iterations);
private:
    ISchedule& schedule_;
    ISearchModel& search_model_;
    size_t moves_;
};

#define ANNEALING_SEARCHER_TEMPLATE template<typename ISchedule, typename ISearchModel>
#define ANNEALING_SEARCHER annealing_searcher<ISchedule, ISearchModel>

ANNEALING_SEARCHER_TEMPLATE
ANNEALING_SEARCHER::annealing_searcher(ISchedule& schedule, ISearchModel& search_model)
    : schedule_(schedule)
    , search_model_(search_model)
    , moves_(0) {}

ANNEALING_SEARCHER_TEMPLATE
void ANNEALING_SEARCHER::search_model(const function_definition& model, size_t iterations) {
    for (size_t done = 0; done < iterations; ++done) {
        schedule_.schedule(moves_++);
        search_model_.search_model(model, 1);
    }
}

#undef ANNEALING_SEARCHER_TEMPLATE
#undef ANNEALING_SEARCHER

#endif
