#ifndef DEFINITION_MAKER_HPP
#define DEFINITION_MAKER_HPP

#include <memory>
#include <string>
#include <utility>
#include "infrastructure/expression_invoker.hpp"
#include "infrastructure/step_charger.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Makes the definition of an expression: its type is read off the expression (its parameter types, and the type of
// its root), and its callable evaluates the expression and is charged one step per call.
template<typename IEvaluate, typename IFindType, typename IInternType>
struct definition_maker {
    definition_maker(IEvaluate& evaluate, IFindType& find_type, IInternType& intern_type);
    std::shared_ptr<const function_definition> make_definition(std::string name, std::shared_ptr<expression> e);
private:
    IEvaluate& evaluate_;
    IFindType& find_type_;
    IInternType& intern_type_;
};

#define DEFINITION_MAKER_TEMPLATE template<typename IEvaluate, typename IFindType, typename IInternType>
#define DEFINITION_MAKER definition_maker<IEvaluate, IFindType, IInternType>

DEFINITION_MAKER_TEMPLATE
DEFINITION_MAKER::definition_maker(IEvaluate& evaluate, IFindType& find_type, IInternType& intern_type)
    : evaluate_(evaluate)
    , find_type_(find_type)
    , intern_type_(intern_type) {}

DEFINITION_MAKER_TEMPLATE
std::shared_ptr<const function_definition> DEFINITION_MAKER::make_definition(std::string name,
                                                                             std::shared_ptr<expression> e) {
    const type* const function_type = intern_type_.intern(type{.content = function_signature{
        .parameter_types = e->parameter_types, .return_type = find_type_.find_type(*e, e->root)}});
    return std::make_shared<const function_definition>(
        function_definition{.name = std::move(name),
                            .function_type = function_type,
                            .callable = step_charger(expression_invoker<IEvaluate>(evaluate_, e)),
                            .expression = e});
}

#undef DEFINITION_MAKER_TEMPLATE
#undef DEFINITION_MAKER

#endif
