#include "runtime/evaluator_runtime.hpp"

evaluator_runtime::evaluator_runtime(function_pool& bodies)
    : manifest_(bodies) {}

std::any evaluator_runtime::evaluate(body_id body, const node* root, const std::vector<std::any>& arguments) {
    return manifest_.evaluator_.evaluate(body, root, arguments);
}
