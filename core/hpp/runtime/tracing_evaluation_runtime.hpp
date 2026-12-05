#ifndef TRACING_EVALUATION_RUNTIME_HPP
#define TRACING_EVALUATION_RUNTIME_HPP

#include <any>
#include <vector>
#include "infrastructure/function_pool.hpp"
#include "infrastructure/trace.hpp"
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"
#include "value_objects/tracing_evaluation_manifest.hpp"

// Evaluates and records every activation's argument row and every node's output into the trace.
struct tracing_evaluation_runtime {
    tracing_evaluation_runtime(function_pool& bodies, trace& record);
    std::any evaluate(body_id body, const node* root, const std::vector<std::any>& arguments);
private:
    tracing_evaluation_manifest manifest_;
};

#endif
