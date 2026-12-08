#ifndef VALUE_PRINTER_HPP
#define VALUE_PRINTER_HPP

#include <any>
#include <string>
#include <typeindex>
#include <variant>
#include "value_objects/type.hpp"

// Writes a value of a type as text, by the type's format. A function value prints as `<function>`: function values
// are not canonical, so no two of them print as the same key unless they are the same object's copies.
template<typename IGetFormat>
struct value_printer {
    value_printer(IGetFormat& get_format);
    std::string print_value(const type* printed, const std::any& value) const;
private:
    IGetFormat& get_format_;
};

#define VALUE_PRINTER_TEMPLATE template<typename IGetFormat>
#define VALUE_PRINTER value_printer<IGetFormat>

VALUE_PRINTER_TEMPLATE
VALUE_PRINTER::value_printer(IGetFormat& get_format)
    : get_format_(get_format) {}

VALUE_PRINTER_TEMPLATE
std::string VALUE_PRINTER::print_value(const type* printed, const std::any& value) const {
    const std::type_index* base = std::get_if<std::type_index>(&printed->content);
    if (base == nullptr) return "<function>";
    return get_format_.get(*base).print(value);
}

#undef VALUE_PRINTER_TEMPLATE
#undef VALUE_PRINTER

#endif
