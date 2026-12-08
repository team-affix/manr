#ifndef TYPE_REGISTRAR_HPP
#define TYPE_REGISTRAR_HPP

#include <typeindex>
#include <utility>
#include "value_objects/type.hpp"
#include "value_objects/type_equality.hpp"
#include "value_objects/type_format.hpp"

// Registers a domain's base type: interns it and stores its equality and its format. Returns the interned type.
template<typename IInternType, typename IInsertEquality, typename IInsertFormat>
struct type_registrar {
    type_registrar(IInternType& intern_type, IInsertEquality& insert_equality, IInsertFormat& insert_format);
    const type* register_type(std::type_index key, type_equality equality, type_format format);
private:
    IInternType& intern_type_;
    IInsertEquality& insert_equality_;
    IInsertFormat& insert_format_;
};

#define TYPE_REGISTRAR_TEMPLATE template<typename IInternType, typename IInsertEquality, typename IInsertFormat>
#define TYPE_REGISTRAR type_registrar<IInternType, IInsertEquality, IInsertFormat>

TYPE_REGISTRAR_TEMPLATE
TYPE_REGISTRAR::type_registrar(IInternType& intern_type, IInsertEquality& insert_equality,
                               IInsertFormat& insert_format)
    : intern_type_(intern_type)
    , insert_equality_(insert_equality)
    , insert_format_(insert_format) {}

TYPE_REGISTRAR_TEMPLATE
const type* TYPE_REGISTRAR::register_type(std::type_index key, type_equality equality, type_format format) {
    insert_equality_.insert(key, std::move(equality));
    insert_format_.insert(key, std::move(format));
    return intern_type_.intern(type{.content = key});
}

#undef TYPE_REGISTRAR_TEMPLATE
#undef TYPE_REGISTRAR

#endif
