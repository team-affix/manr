#ifndef BODY_DEFINITION_MAKER_HPP
#define BODY_DEFINITION_MAKER_HPP

#include <memory>
#include <string>
#include <utility>
#include "infrastructure/body.hpp"
#include "infrastructure/body_invoker.hpp"
#include "infrastructure/function_definition_releaser.hpp"
#include "infrastructure/step_charger.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Makes the definition of a body: its type is read off the body (its parameter types, and the type of its root), its
// callable evaluates the body and is charged one step per call, and it is in the body table for as long as it lives.
template<typename IEvaluate, typename IFindType, typename IInternType, typename IInsertBody, typename IEraseBody>
struct body_definition_maker {
    body_definition_maker(IEvaluate& evaluate, IFindType& find_type, IInternType& intern_type,
                          IInsertBody& insert_body, IEraseBody& erase_body);
    std::shared_ptr<const function_definition> make_body_definition(std::string name, std::shared_ptr<body> syntax);
private:
    IEvaluate& evaluate_;
    IFindType& find_type_;
    IInternType& intern_type_;
    IInsertBody& insert_body_;
    IEraseBody& erase_body_;
};

#define BODY_DEFINITION_MAKER_TEMPLATE \
    template<typename IEvaluate, typename IFindType, typename IInternType, typename IInsertBody, typename IEraseBody>
#define BODY_DEFINITION_MAKER body_definition_maker<IEvaluate, IFindType, IInternType, IInsertBody, IEraseBody>

BODY_DEFINITION_MAKER_TEMPLATE
BODY_DEFINITION_MAKER::body_definition_maker(IEvaluate& evaluate, IFindType& find_type, IInternType& intern_type,
                                             IInsertBody& insert_body, IEraseBody& erase_body)
    : evaluate_(evaluate)
    , find_type_(find_type)
    , intern_type_(intern_type)
    , insert_body_(insert_body)
    , erase_body_(erase_body) {}

BODY_DEFINITION_MAKER_TEMPLATE
std::shared_ptr<const function_definition> BODY_DEFINITION_MAKER::make_body_definition(std::string name,
                                                                                       std::shared_ptr<body> syntax) {
    const type* const function_type = intern_type_.intern(type{.content = function_signature{
        .parameter_types = syntax->get_parameter_types(),
        .return_type = find_type_.find_type(*syntax, syntax->get_root())}});
    body* const inserted = syntax.get();
    std::shared_ptr<const function_definition> made(
        new function_definition{.name = std::move(name),
                                .function_type = function_type,
                                .callable = step_charger(body_invoker<IEvaluate>(evaluate_, std::move(syntax)))},
        function_definition_releaser<IEraseBody>{.erase_body_ = &erase_body_});
    insert_body_.insert(made.get(), inserted);
    return made;
}

#undef BODY_DEFINITION_MAKER_TEMPLATE
#undef BODY_DEFINITION_MAKER

#endif
