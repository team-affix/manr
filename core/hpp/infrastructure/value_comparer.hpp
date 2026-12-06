#ifndef VALUE_COMPARER_HPP
#define VALUE_COMPARER_HPP

#include <any>
#include <typeindex>
#include <variant>
#include "value_objects/type.hpp"

// Says whether two values of one type are equal, by the type's descriptor. Function values are never compared: two of
// them are never equal, so nothing whose output is a function can be shown to agree with anything.
template<typename IGetTypeDescriptor>
struct value_comparer {
    value_comparer(IGetTypeDescriptor& get_type_descriptor);
    bool compare_values(const type* compared, const std::any& left, const std::any& right) const;
private:
    IGetTypeDescriptor& get_type_descriptor_;
};

#define VALUE_COMPARER_TEMPLATE template<typename IGetTypeDescriptor>
#define VALUE_COMPARER value_comparer<IGetTypeDescriptor>

VALUE_COMPARER_TEMPLATE
VALUE_COMPARER::value_comparer(IGetTypeDescriptor& get_type_descriptor)
    : get_type_descriptor_(get_type_descriptor) {}

VALUE_COMPARER_TEMPLATE
bool VALUE_COMPARER::compare_values(const type* compared, const std::any& left, const std::any& right) const {
    const std::type_index* base = std::get_if<std::type_index>(&compared->content);
    if (base == nullptr) return false;
    return get_type_descriptor_.get(*base).equals(left, right);
}

#undef VALUE_COMPARER_TEMPLATE
#undef VALUE_COMPARER

#endif
