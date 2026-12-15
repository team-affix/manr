#include "infrastructure/signature_finder.hpp"
#include "value_objects/expression.hpp"


function_signature signature_finder::find_signature(const cut& searched, const cut_region& region) const {
    const size_t argument_count = region.reads_arguments ? searched.expression->parameter_count : 0;
    return function_signature{.parameter_count = region.edges.size() + argument_count};
}
