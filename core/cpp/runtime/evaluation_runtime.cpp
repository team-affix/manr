#include "runtime/evaluation_runtime.hpp"

evaluation_runtime::evaluation_runtime(function_pool& bodies)
    : manifest_(bodies) {}

std::any evaluation_runtime::evaluate(body_id body, const node* root, const std::vector<std::any>& arguments) {
    return manifest_.evaluator_.evaluate(body, root, arguments);
}
