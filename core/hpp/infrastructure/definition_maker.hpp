#ifndef DEFINITION_MAKER_HPP
#define DEFINITION_MAKER_HPP

#include <memory>
#include <string>
#include <utility>
#include "infrastructure/expression_invoker.hpp"
#include "infrastructure/step_charger.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

// Makes the definition of an expression: it takes as many bits as the expression, and its callable evaluates the
// expression and is charged one step per call.
template<typename IEvaluate>
struct definition_maker {
    definition_maker(IEvaluate& evaluate);
    std::shared_ptr<const function_definition> make_definition(std::string name, std::shared_ptr<expression> e);
private:
    IEvaluate& evaluate_;
};

#define DEFINITION_MAKER_TEMPLATE template<typename IEvaluate>
#define DEFINITION_MAKER definition_maker<IEvaluate>

DEFINITION_MAKER_TEMPLATE
DEFINITION_MAKER::definition_maker(IEvaluate& evaluate)
    : evaluate_(evaluate) {}

DEFINITION_MAKER_TEMPLATE
std::shared_ptr<const function_definition> DEFINITION_MAKER::make_definition(std::string name,
                                                                             std::shared_ptr<expression> e) {
    const size_t parameter_count = e->parameter_count;
    return std::make_shared<const function_definition>(
        function_definition{.name = std::move(name),
                            .parameter_count = parameter_count,
                            .callable = step_charger(expression_invoker<IEvaluate>(evaluate_, e)),
                            .expression = e});
}

#undef DEFINITION_MAKER_TEMPLATE
#undef DEFINITION_MAKER

#endif
