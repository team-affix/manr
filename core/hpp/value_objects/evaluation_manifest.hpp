#ifndef EVALUATION_MANIFEST_HPP
#define EVALUATION_MANIFEST_HPP

#include "infrastructure/evaluator.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_cache_stack.hpp"

// Evaluation that records nothing: the evaluator's frames are only the node output cache stack. The function pool is
// shared with the rest of the system, so it is not owned here.
struct evaluation_manifest {
    using evaluator_t = evaluator<function_pool, node_output_cache_stack, node_output_cache_stack,
                                  node_output_cache_stack, node_output_cache_stack>;

    evaluation_manifest(function_pool& bodies);

    node_output_cache_stack cache_stack_;
    evaluator_t evaluator_;
};

#endif
