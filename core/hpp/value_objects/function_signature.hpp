#ifndef FUNCTION_SIGNATURE_HPP
#define FUNCTION_SIGNATURE_HPP

#include <compare>
#include <typeindex>
#include <vector>

// The types a function takes and the type it returns, each the C++ type of the payload. Types are compared by these
// keys alone; how a type compares and hashes its values is looked up in the value type table.
struct function_signature {
    std::vector<std::type_index> parameter_types;
    std::type_index return_type;
    auto operator<=>(const function_signature&) const = default;
};

#endif
