#ifndef DEFAULT_LITERAL_MAKER_HPP
#define DEFAULT_LITERAL_MAKER_HPP

#include <any>
#include <memory>
#include <string>
#include <utility>
#include "infrastructure/default_literal_callable.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Makes a literal: a nullary primitive that returns one value and prints as it. `37` is a definition named `37`.
template<typename IPrintValue, typename IInternType, typename IMakePrimitive>
struct default_literal_maker {
    default_literal_maker(IPrintValue& print_value, IInternType& intern_type, IMakePrimitive& make_primitive);
    std::shared_ptr<const function_definition> make_literal(const type* value_type, std::any value) const;
private:
    IPrintValue& print_value_;
    IInternType& intern_type_;
    IMakePrimitive& make_primitive_;
};

#define DEFAULT_LITERAL_MAKER_TEMPLATE template<typename IPrintValue, typename IInternType, typename IMakePrimitive>
#define DEFAULT_LITERAL_MAKER default_literal_maker<IPrintValue, IInternType, IMakePrimitive>

DEFAULT_LITERAL_MAKER_TEMPLATE
DEFAULT_LITERAL_MAKER::default_literal_maker(IPrintValue& print_value, IInternType& intern_type,
                                             IMakePrimitive& make_primitive)
    : print_value_(print_value)
    , intern_type_(intern_type)
    , make_primitive_(make_primitive) {}

DEFAULT_LITERAL_MAKER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_LITERAL_MAKER::make_literal(const type* value_type,
                                                                               std::any value) const {
    const type* const function_type =
        intern_type_.intern(type{.content = function_signature{.parameter_types = {}, .return_type = value_type}});
    std::string name = print_value_.print_value(value_type, value);
    return make_primitive_.make_primitive(std::move(name), function_type, default_literal_callable(std::move(value)));
}

#undef DEFAULT_LITERAL_MAKER_TEMPLATE
#undef DEFAULT_LITERAL_MAKER

#endif
