#ifndef CHECKPOINT_RESTORER_HPP
#define CHECKPOINT_RESTORER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"
#include "debug_assert.hpp"

// Puts a model of shared syntax back as a checkpoint has it: what the model reaches, the keys of its bits and the
// recent cuts are all forgotten, its expression becomes a fresh copy of the checkpoint's, helpers and all, so the
// checkpoint stays as it is whatever the model does next, and it is traced on the samples and listed afresh. Node IDs
// go on from where they are: the checkpoint's nodes keep theirs, which are all older. The checkpoint traced within
// the budget when it was kept, so it does again.
template<typename IClearReach, typename IClearColumns, typename IClearCuts, typename ICopyModel, typename ITraceModel,
         typename IIndexModel>
struct checkpoint_restorer {
    checkpoint_restorer(IClearReach& clear_reach, IClearColumns& clear_columns, IClearCuts& clear_cuts,
                        ICopyModel& copy_model, ITraceModel& trace_model, IIndexModel& index_model,
                        const std::vector<sample>& samples, size_t budget);
    void restore_checkpoint(const function_definition& model, const function_definition& kept);
private:
    IClearReach& clear_reach_;
    IClearColumns& clear_columns_;
    IClearCuts& clear_cuts_;
    ICopyModel& copy_model_;
    ITraceModel& trace_model_;
    IIndexModel& index_model_;
    const std::vector<sample>& samples_;
    size_t budget_;
};

#define CHECKPOINT_RESTORER_TEMPLATE                                                                                 \
    template<typename IClearReach, typename IClearColumns, typename IClearCuts, typename ICopyModel,                \
             typename ITraceModel, typename IIndexModel>
#define CHECKPOINT_RESTORER                                                                                          \
    checkpoint_restorer<IClearReach, IClearColumns, IClearCuts, ICopyModel, ITraceModel, IIndexModel>

CHECKPOINT_RESTORER_TEMPLATE
CHECKPOINT_RESTORER::checkpoint_restorer(IClearReach& clear_reach, IClearColumns& clear_columns,
                                         IClearCuts& clear_cuts, ICopyModel& copy_model, ITraceModel& trace_model,
                                         IIndexModel& index_model, const std::vector<sample>& samples, size_t budget)
    : clear_reach_(clear_reach)
    , clear_columns_(clear_columns)
    , clear_cuts_(clear_cuts)
    , copy_model_(copy_model)
    , trace_model_(trace_model)
    , index_model_(index_model)
    , samples_(samples)
    , budget_(budget) {}

CHECKPOINT_RESTORER_TEMPLATE
void CHECKPOINT_RESTORER::restore_checkpoint(const function_definition& model, const function_definition& kept) {
    clear_reach_.clear();
    clear_columns_.clear();
    clear_cuts_.clear();
    const std::shared_ptr<const function_definition> copied = copy_model_.copy_model(kept);
    *model.expression = *copied->expression;
    const bool traced = trace_model_.trace_model(model, samples_, budget_);
    DEBUG_ASSERT(traced);
    index_model_.index_model(*model.expression);
}

#undef CHECKPOINT_RESTORER_TEMPLATE
#undef CHECKPOINT_RESTORER

#endif
