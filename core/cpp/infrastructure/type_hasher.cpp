#include "infrastructure/type_hasher.hpp"

#include <functional>
#include <typeindex>
#include <variant>

size_t type_hasher::operator()(const type& hashed) const {
    const std::type_index* base = std::get_if<std::type_index>(&hashed.content);
    if (base != nullptr) return base->hash_code();

    const function_signature& signature = std::get<function_signature>(hashed.content);
    const std::hash<const type*> hash_address;
    size_t combined = hash_address(signature.return_type);
    for (const type* parameter_type : signature.parameter_types)
        combined = combined * 31 + hash_address(parameter_type);
    return combined;
}
