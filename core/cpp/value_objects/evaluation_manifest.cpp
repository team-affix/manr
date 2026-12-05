#include "value_objects/evaluation_manifest.hpp"

evaluation_manifest::evaluation_manifest(function_pool& bodies)
    : cache_stack_()
    , evaluator_(bodies, cache_stack_, cache_stack_, cache_stack_, cache_stack_) {}
