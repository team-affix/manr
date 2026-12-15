#ifndef REGISTERED_SYNTHESIZER_HPP
#define REGISTERED_SYNTHESIZER_HPP

#include <compare>
#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// A synthesizer whatever its type: the synthesizer, which its owner keeps alive, and the function that calls its
// `synthesize` on it. What a solving session registers, so the synthesizers it tries are chosen at runtime.
struct registered_synthesizer {
    using synthesize_t = std::shared_ptr<const function_definition> (*)(void* synthesizer,
                                                                        const function_signature& signature,
                                                                        const std::vector<example>& rows);

    void* synthesizer;
    synthesize_t synthesize;
    auto operator<=>(const registered_synthesizer&) const = default;
};

#endif
