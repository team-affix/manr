#ifndef BEST_MODEL_RECORDER_HPP
#define BEST_MODEL_RECORDER_HPP

#include <cstddef>
#include "value_objects/function_definition.hpp"

// Records the model as the best if it is smaller than any before: printed, with how many models it has been shown so
// far, and a copy of it kept aside.
template<typename IGetNodeCount, typename IGetBestSize, typename ISetBest, typename IPrintModel, typename ICopyModel,
         typename ISetModel>
struct best_model_recorder {
    best_model_recorder(IGetNodeCount& get_node_count, IGetBestSize& get_best_size, ISetBest& set_best,
                        IPrintModel& print_model, ICopyModel& copy_model, ISetModel& set_model);
    void record_model(const function_definition& model);
private:
    IGetNodeCount& get_node_count_;
    IGetBestSize& get_best_size_;
    ISetBest& set_best_;
    IPrintModel& print_model_;
    ICopyModel& copy_model_;
    ISetModel& set_model_;
    size_t shown_;
};

#define BEST_MODEL_RECORDER_TEMPLATE                                                                                 \
    template<typename IGetNodeCount, typename IGetBestSize, typename ISetBest, typename IPrintModel,                \
             typename ICopyModel, typename ISetModel>
#define BEST_MODEL_RECORDER                                                                                          \
    best_model_recorder<IGetNodeCount, IGetBestSize, ISetBest, IPrintModel, ICopyModel, ISetModel>

BEST_MODEL_RECORDER_TEMPLATE
BEST_MODEL_RECORDER::best_model_recorder(IGetNodeCount& get_node_count, IGetBestSize& get_best_size,
                                         ISetBest& set_best, IPrintModel& print_model, ICopyModel& copy_model,
                                         ISetModel& set_model)
    : get_node_count_(get_node_count)
    , get_best_size_(get_best_size)
    , set_best_(set_best)
    , print_model_(print_model)
    , copy_model_(copy_model)
    , set_model_(set_model)
    , shown_(0) {}

BEST_MODEL_RECORDER_TEMPLATE
void BEST_MODEL_RECORDER::record_model(const function_definition& model) {
    ++shown_;
    const size_t size = get_node_count_.get_node_count();
    if (size >= get_best_size_.get_size()) return;
    set_best_.set_best(size, shown_, print_model_.print_model(model));
    set_model_.set_model(copy_model_.copy_model(model));
}

#undef BEST_MODEL_RECORDER_TEMPLATE
#undef BEST_MODEL_RECORDER

#endif
