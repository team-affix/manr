#ifndef TRACING_EVALUATOR_MANIFEST_HPP
#define TRACING_EVALUATOR_MANIFEST_HPP

#include "infrastructure/column_recording_node_output_cacher.hpp"
#include "infrastructure/context_input_row_recording_frame_pusher.hpp"
#include "infrastructure/context_input_row_table.hpp"
#include "infrastructure/evaluator.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_cache_stack.hpp"
#include "infrastructure/node_output_column_table.hpp"

// An evaluator that records what it sees: pushing a frame also appends the activation's arguments to its context's
// input rows, and caching a node's output also appends it to the node's output column. The function pool and both
// tables are shared with the rest of the system, so they are not owned here.
struct tracing_evaluator_manifest {
    using frame_pusher_t = context_input_row_recording_frame_pusher<context_input_row_table, node_output_cache_stack>;
    using node_output_cacher_t = column_recording_node_output_cacher<node_output_cache_stack, node_output_column_table>;
    using evaluator_t = evaluator<function_pool, frame_pusher_t, node_output_cache_stack, node_output_cache_stack,
                                  node_output_cacher_t>;

    tracing_evaluator_manifest(function_pool& bodies, context_input_row_table& context_input_rows,
                               node_output_column_table& node_output_columns);

    node_output_cache_stack cache_stack_;
    frame_pusher_t frame_pusher_;
    node_output_cacher_t node_output_cacher_;
    evaluator_t evaluator_;
};

#endif
