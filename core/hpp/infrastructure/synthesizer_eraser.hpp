#ifndef SYNTHESIZER_ERASER_HPP
#define SYNTHESIZER_ERASER_HPP

#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/registered_synthesizer.hpp"

// Erases a synthesizer's type, so it can be registered beside synthesizers of other types. The synthesizer is held by
// address: whoever erases it keeps it alive while it is registered.
template<typename ISynthesize>
struct synthesizer_eraser {
    registered_synthesizer erase_synthesizer(ISynthesize& erased) const;
private:
    static std::shared_ptr<const function_definition> synthesize_erased(void* synthesizer,
                                                                        const function_signature& signature,
                                                                        const std::vector<example>& rows);
};

#define SYNTHESIZER_ERASER_TEMPLATE template<typename ISynthesize>
#define SYNTHESIZER_ERASER synthesizer_eraser<ISynthesize>

SYNTHESIZER_ERASER_TEMPLATE
registered_synthesizer SYNTHESIZER_ERASER::erase_synthesizer(ISynthesize& erased) const {
    return registered_synthesizer{.synthesizer = &erased, .synthesize = &SYNTHESIZER_ERASER::synthesize_erased};
}

SYNTHESIZER_ERASER_TEMPLATE
std::shared_ptr<const function_definition> SYNTHESIZER_ERASER::synthesize_erased(void* synthesizer,
                                                                                 const function_signature& signature,
                                                                                 const std::vector<example>& rows) {
    return static_cast<ISynthesize*>(synthesizer)->synthesize(signature, rows);
}

#undef SYNTHESIZER_ERASER_TEMPLATE
#undef SYNTHESIZER_ERASER

#endif
