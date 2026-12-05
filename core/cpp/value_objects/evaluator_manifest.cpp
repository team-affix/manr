#include "value_objects/evaluator_manifest.hpp"

evaluator_manifest::evaluator_manifest(function_pool& bodies)
    : cache_stack_()
    , evaluator_(bodies, cache_stack_, cache_stack_, cache_stack_, cache_stack_) {}
