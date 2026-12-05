#ifndef EVALUATOR_MANIFEST_HPP
#define EVALUATOR_MANIFEST_HPP

#include "infrastructure/evaluator.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_cache_stack.hpp"

// An evaluator that records nothing: its frames are only the node output cache stack. The function pool is
// shared with the rest of the system, so it is not owned here.
struct evaluator_manifest {
    using evaluator_t = evaluator<function_pool, node_output_cache_stack, node_output_cache_stack,
                                  node_output_cache_stack, node_output_cache_stack>;

    evaluator_manifest(function_pool& bodies);

    node_output_cache_stack cache_stack_;
    evaluator_t evaluator_;
};

#endif
