#include "value_objects/tracing_evaluator_manifest.hpp"

tracing_evaluator_manifest::tracing_evaluator_manifest(function_pool& bodies,
                                                       context_input_row_table& context_input_rows,
                                                       node_output_column_table& node_output_columns)
    : cache_stack_()
    , frame_pusher_(context_input_rows, cache_stack_)
    , node_output_cacher_(cache_stack_, node_output_columns)
    , evaluator_(bodies, frame_pusher_, cache_stack_, cache_stack_, node_output_cacher_) {}
