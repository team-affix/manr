#ifndef MODEL_SOLVER_HPP
#define MODEL_SOLVER_HPP

#include <cstddef>
#include <limits>
#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// Finds a small model of some examples. The injected synthesizers propose models of the deduplicated rows, in order,
// from the data alone; each one smaller than the best so far is traced and reduced by cut replacement, and the
// smallest is kept, its trace the last made. Returns null when none is proposed or none traces within the budget.
template<typename IDeduplicate, typename ICollectCandidates, typename ITraceModel, typename IReduce,
         typename ICountSize>
struct model_solver {
    model_solver(IDeduplicate& deduplicate, ICollectCandidates& collect_candidates, ITraceModel& trace_model,
                 IReduce& reduce, ICountSize& count_size);
    std::shared_ptr<const function_definition> solve(const function_signature& signature,
                                                     const std::vector<example>& examples, size_t budget) const;
private:
    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    ITraceModel& trace_model_;
    IReduce& reduce_;
    ICountSize& count_size_;
};

#define MODEL_SOLVER_TEMPLATE                                                                                          \
    template<typename IDeduplicate, typename ICollectCandidates, typename ITraceModel, typename IReduce,               \
             typename ICountSize>
#define MODEL_SOLVER model_solver<IDeduplicate, ICollectCandidates, ITraceModel, IReduce, ICountSize>

MODEL_SOLVER_TEMPLATE
MODEL_SOLVER::model_solver(IDeduplicate& deduplicate, ICollectCandidates& collect_candidates,
                           ITraceModel& trace_model, IReduce& reduce, ICountSize& count_size)
    : deduplicate_(deduplicate)
    , collect_candidates_(collect_candidates)
    , trace_model_(trace_model)
    , reduce_(reduce)
    , count_size_(count_size) {}

MODEL_SOLVER_TEMPLATE
std::shared_ptr<const function_definition> MODEL_SOLVER::solve(const function_signature& signature,
                                                               const std::vector<example>& examples,
                                                               size_t budget) const {
    const std::vector<example> rows = deduplicate_.deduplicate(signature, examples);
    std::shared_ptr<const function_definition> kept;
    std::shared_ptr<const function_definition> last_traced;
    size_t smallest = std::numeric_limits<size_t>::max();
    for (const std::shared_ptr<const function_definition>& candidate :
         collect_candidates_.collect_candidates(signature, rows)) {
        if (count_size_.count_size(*candidate->expression) >= smallest) continue;
        last_traced = candidate;
        if (!trace_model_.trace_model(*candidate, examples, budget)) continue;
        reduce_.reduce(*candidate->expression);
        const size_t size = count_size_.count_size(*candidate->expression);
        if (size >= smallest) continue;
        kept = candidate;
        smallest = size;
    }
    if (kept == nullptr) return nullptr;
    if (last_traced != kept && !trace_model_.trace_model(*kept, examples, budget)) return nullptr;
    return kept;
}

#undef MODEL_SOLVER_TEMPLATE
#undef MODEL_SOLVER

#endif
