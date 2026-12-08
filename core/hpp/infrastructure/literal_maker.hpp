#ifndef LITERAL_MAKER_HPP
#define LITERAL_MAKER_HPP

#include <any>
#include <memory>
#include <string>
#include <utility>
#include "infrastructure/literal_callable.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Makes a literal: a nullary primitive that returns one value and prints as it. `37` is a definition named `37`.
template<typename IPrintValue, typename IInternType, typename IMakePrimitive>
struct literal_maker {
    literal_maker(IPrintValue& print_value, IInternType& intern_type, IMakePrimitive& make_primitive);
    std::shared_ptr<const function_definition> make_literal(const type* value_type, std::any value) const;
private:
    IPrintValue& print_value_;
    IInternType& intern_type_;
    IMakePrimitive& make_primitive_;
};

#define LITERAL_MAKER_TEMPLATE template<typename IPrintValue, typename IInternType, typename IMakePrimitive>
#define LITERAL_MAKER literal_maker<IPrintValue, IInternType, IMakePrimitive>

LITERAL_MAKER_TEMPLATE
LITERAL_MAKER::literal_maker(IPrintValue& print_value, IInternType& intern_type, IMakePrimitive& make_primitive)
    : print_value_(print_value)
    , intern_type_(intern_type)
    , make_primitive_(make_primitive) {}

LITERAL_MAKER_TEMPLATE
std::shared_ptr<const function_definition> LITERAL_MAKER::make_literal(const type* value_type, std::any value) const {
    const type* const function_type =
        intern_type_.intern(type{.content = function_signature{.parameter_types = {}, .return_type = value_type}});
    std::string name = print_value_.print_value(value_type, value);
    return make_primitive_.make_primitive(std::move(name), function_type, literal_callable(std::move(value)));
}

#undef LITERAL_MAKER_TEMPLATE
#undef LITERAL_MAKER

#endif
