#include "runtime/tracing_evaluation_runtime.hpp"

tracing_evaluation_runtime::tracing_evaluation_runtime(function_pool& bodies, trace& record)
    : manifest_(bodies, record) {}

std::any tracing_evaluation_runtime::evaluate(body_id body, const node* root, const std::vector<std::any>& arguments) {
    return manifest_.evaluator_.evaluate(body, root, arguments);
}
