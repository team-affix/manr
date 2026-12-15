#include "infrastructure/primitive_maker.hpp"

#include <utility>
#include "infrastructure/step_charger.hpp"

std::shared_ptr<const function_definition> primitive_maker::make_primitive(
    std::string name, size_t parameter_count, function_definition::callable_t callable) const {
    return std::make_shared<const function_definition>(
        function_definition{.name = std::move(name),
                            .parameter_count = parameter_count,
                            .callable = step_charger(std::move(callable)),
                            .expression = nullptr});
}
