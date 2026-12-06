#include "infrastructure/primitive_definition_maker.hpp"

#include <utility>
#include "infrastructure/step_charger.hpp"

std::shared_ptr<const function_definition> primitive_definition_maker::make_primitive_definition(
    std::string name, const type* function_type, function_definition::callable_t callable) {
    return std::make_shared<const function_definition>(function_definition{
        .name = std::move(name), .function_type = function_type, .callable = step_charger(std::move(callable))});
}
