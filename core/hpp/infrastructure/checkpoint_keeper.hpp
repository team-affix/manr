#ifndef CHECKPOINT_KEEPER_HPP
#define CHECKPOINT_KEEPER_HPP

#include <cstddef>
#include "value_objects/checkpoint.hpp"
#include "value_objects/function_definition.hpp"
#include "debug_assert.hpp"

// How many checkpoints are kept, unless the caller says otherwise.
inline constexpr size_t k_core_default_checkpoint_capacity = 8;

// Keeps the model as a checkpoint, if it is worth going back to: a copy of it, with its size. A model of a size
// already kept is not kept again, so going back to a checkpoint does not fill the checkpoints with it. While there is
// room the model is added; after that it takes the place of the largest checkpoint, the first of them, if it is
// smaller, so the checkpoints kept are the smallest models the search was at when it kept one.
template<typename IGetNodeCount, typename IGetCheckpointCount, typename IGetCheckpoint, typename ICopyModel,
         typename IAddCheckpoint, typename ISetCheckpoint>
struct checkpoint_keeper {
    checkpoint_keeper(IGetNodeCount& get_node_count, IGetCheckpointCount& get_checkpoint_count,
                      IGetCheckpoint& get_checkpoint, ICopyModel& copy_model, IAddCheckpoint& add_checkpoint,
                      ISetCheckpoint& set_checkpoint, size_t capacity = k_core_default_checkpoint_capacity);
    void keep_checkpoint(const function_definition& model);
private:
    IGetNodeCount& get_node_count_;
    IGetCheckpointCount& get_checkpoint_count_;
    IGetCheckpoint& get_checkpoint_;
    ICopyModel& copy_model_;
    IAddCheckpoint& add_checkpoint_;
    ISetCheckpoint& set_checkpoint_;
    size_t capacity_;
};

#define CHECKPOINT_KEEPER_TEMPLATE                                                                                   \
    template<typename IGetNodeCount, typename IGetCheckpointCount, typename IGetCheckpoint, typename ICopyModel,    \
             typename IAddCheckpoint, typename ISetCheckpoint>
#define CHECKPOINT_KEEPER                                                                                            \
    checkpoint_keeper<IGetNodeCount, IGetCheckpointCount, IGetCheckpoint, ICopyModel, IAddCheckpoint, ISetCheckpoint>

CHECKPOINT_KEEPER_TEMPLATE
CHECKPOINT_KEEPER::checkpoint_keeper(IGetNodeCount& get_node_count, IGetCheckpointCount& get_checkpoint_count,
                                     IGetCheckpoint& get_checkpoint, ICopyModel& copy_model,
                                     IAddCheckpoint& add_checkpoint, ISetCheckpoint& set_checkpoint, size_t capacity)
    : get_node_count_(get_node_count)
    , get_checkpoint_count_(get_checkpoint_count)
    , get_checkpoint_(get_checkpoint)
    , copy_model_(copy_model)
    , add_checkpoint_(add_checkpoint)
    , set_checkpoint_(set_checkpoint)
    , capacity_(capacity) {}

CHECKPOINT_KEEPER_TEMPLATE
void CHECKPOINT_KEEPER::keep_checkpoint(const function_definition& model) {
    DEBUG_ASSERT(capacity_ > 0);
    const size_t size = get_node_count_.get_node_count();
    const size_t kept = get_checkpoint_count_.get_checkpoint_count();
    size_t largest = 0;
    for (size_t index = 0; index < kept; ++index) {
        const size_t kept_size = get_checkpoint_.get_checkpoint(index).size;
        if (kept_size == size) return;
        if (kept_size > get_checkpoint_.get_checkpoint(largest).size) largest = index;
    }
    const bool room = kept < capacity_;
    if (room) {
        add_checkpoint_.add_checkpoint(checkpoint{.model = copy_model_.copy_model(model), .size = size});
        return;
    }
    if (size >= get_checkpoint_.get_checkpoint(largest).size) return;
    set_checkpoint_.set_checkpoint(largest, checkpoint{.model = copy_model_.copy_model(model), .size = size});
}

#undef CHECKPOINT_KEEPER_TEMPLATE
#undef CHECKPOINT_KEEPER

#endif
