#ifndef EVALUATION_RUNTIME_HPP
#define EVALUATION_RUNTIME_HPP

#include <any>
#include <vector>
#include "infrastructure/function_pool.hpp"
#include "value_objects/body_id.hpp"
#include "value_objects/evaluation_manifest.hpp"
#include "value_objects/node.hpp"

// Evaluates without recording anything; what a candidate check runs.
struct evaluation_runtime {
    evaluation_runtime(function_pool& bodies);
    std::any evaluate(body_id body, const node* root, const std::vector<std::any>& arguments);
private:
    evaluation_manifest manifest_;
};

#endif
