#include "value_objects/tracing_evaluation_manifest.hpp"

tracing_evaluation_manifest::tracing_evaluation_manifest(function_pool& bodies, trace& record)
    : cache_stack_()
    , frame_pusher_(record, cache_stack_)
    , node_output_cacher_(cache_stack_, record)
    , evaluator_(bodies, frame_pusher_, cache_stack_, cache_stack_, node_output_cacher_) {}
