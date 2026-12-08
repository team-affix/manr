#include "infrastructure/primitive_maker.hpp"

#include <utility>
#include "infrastructure/step_charger.hpp"

std::shared_ptr<const function_definition> primitive_maker::make_primitive(
    std::string name, const type* function_type, function_definition::callable_t callable) const {
    return std::make_shared<const function_definition>(
        function_definition{.name = std::move(name),
                            .function_type = function_type,
                            .callable = step_charger(std::move(callable)),
                            .expression = nullptr});
}
