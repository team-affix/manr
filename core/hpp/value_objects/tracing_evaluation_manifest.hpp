#ifndef TRACING_EVALUATION_MANIFEST_HPP
#define TRACING_EVALUATION_MANIFEST_HPP

#include "infrastructure/argument_row_recording_frame_pusher.hpp"
#include "infrastructure/column_recording_node_output_cacher.hpp"
#include "infrastructure/evaluator.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_cache_stack.hpp"
#include "infrastructure/trace.hpp"

// Evaluation that records into a trace: pushing a frame also records the activation's argument row, and caching a
// node's output also records it in the node's output column. The function pool and the trace are shared with the
// rest of the system, so they are not owned here.
struct tracing_evaluation_manifest {
    using frame_pusher_t = argument_row_recording_frame_pusher<trace, node_output_cache_stack>;
    using node_output_cacher_t = column_recording_node_output_cacher<node_output_cache_stack, trace>;
    using evaluator_t = evaluator<function_pool, frame_pusher_t, node_output_cache_stack, node_output_cache_stack,
                                  node_output_cacher_t>;

    tracing_evaluation_manifest(function_pool& bodies, trace& record);

    node_output_cache_stack cache_stack_;
    frame_pusher_t frame_pusher_;
    node_output_cacher_t node_output_cacher_;
    evaluator_t evaluator_;
};

#endif
