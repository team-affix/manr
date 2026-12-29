#ifndef MODEL_RESTORER_HPP
#define MODEL_RESTORER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"
#include "debug_assert.hpp"

// Puts a model of shared syntax back as it was at the root of the search: what the model reaches, the keys of its
// bits and the recent cuts are all forgotten, node IDs are made from where they were at the root again, so the same
// moves make the same nodes, its expression is the root's again, and it is traced on the samples
// and listed afresh, as when the search began. The root calls no helper, so its expression is the whole of it, and it
// traces within the budget, as it did then.
template<typename IClearReach, typename IClearColumns, typename IClearCuts, typename IGetRoot,
         typename IFindHelperCall, typename IGetRootNextId, typename ISetNextId, typename ITraceModel,
         typename IIndexModel>
struct model_restorer {
    model_restorer(IClearReach& clear_reach, IClearColumns& clear_columns, IClearCuts& clear_cuts, IGetRoot& get_root,
                   IFindHelperCall& find_helper_call, IGetRootNextId& get_root_next_id, ISetNextId& set_next_id,
                   ITraceModel& trace_model, IIndexModel& index_model, const std::vector<sample>& samples,
                   size_t budget);
    void restore_model(const function_definition& model);
private:
    bool calls_helper(const expression& e) const;
    IClearReach& clear_reach_;
    IClearColumns& clear_columns_;
    IClearCuts& clear_cuts_;
    IGetRoot& get_root_;
    IFindHelperCall& find_helper_call_;
    IGetRootNextId& get_root_next_id_;
    ISetNextId& set_next_id_;
    ITraceModel& trace_model_;
    IIndexModel& index_model_;
    const std::vector<sample>& samples_;
    size_t budget_;
};

#define MODEL_RESTORER_TEMPLATE                                                                                      \
    template<typename IClearReach, typename IClearColumns, typename IClearCuts, typename IGetRoot,                  \
             typename IFindHelperCall, typename IGetRootNextId, typename ISetNextId, typename ITraceModel,          \
             typename IIndexModel>
#define MODEL_RESTORER                                                                                               \
    model_restorer<IClearReach, IClearColumns, IClearCuts, IGetRoot, IFindHelperCall, IGetRootNextId, ISetNextId,   \
                   ITraceModel, IIndexModel>

MODEL_RESTORER_TEMPLATE
MODEL_RESTORER::model_restorer(IClearReach& clear_reach, IClearColumns& clear_columns, IClearCuts& clear_cuts,
                               IGetRoot& get_root, IFindHelperCall& find_helper_call,
                               IGetRootNextId& get_root_next_id, ISetNextId& set_next_id, ITraceModel& trace_model,
                               IIndexModel& index_model, const std::vector<sample>& samples, size_t budget)
    : clear_reach_(clear_reach)
    , clear_columns_(clear_columns)
    , clear_cuts_(clear_cuts)
    , get_root_(get_root)
    , find_helper_call_(find_helper_call)
    , get_root_next_id_(get_root_next_id)
    , set_next_id_(set_next_id)
    , trace_model_(trace_model)
    , index_model_(index_model)
    , samples_(samples)
    , budget_(budget) {}

MODEL_RESTORER_TEMPLATE
void MODEL_RESTORER::restore_model(const function_definition& model) {
    const expression& root = get_root_.get_root();
    DEBUG_ASSERT(!calls_helper(root));
    clear_reach_.clear();
    clear_columns_.clear();
    clear_cuts_.clear();
    set_next_id_.set_next_id(get_root_next_id_.get_root_next_id());
    *model.expression = root;
    const bool traced = trace_model_.trace_model(model, samples_, budget_);
    DEBUG_ASSERT(traced);
    index_model_.index_model(*model.expression);
}

// Whether a node of the expression calls a helper.
MODEL_RESTORER_TEMPLATE
bool MODEL_RESTORER::calls_helper(const expression& e) const {
    for (const auto& [id, found] : e.nodes)
        if (find_helper_call_.find_helper_call(e, id) != nullptr) return true;
    return false;
}

#undef MODEL_RESTORER_TEMPLATE
#undef MODEL_RESTORER

#endif
