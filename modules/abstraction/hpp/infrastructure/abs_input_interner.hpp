#ifndef ABS_INPUT_INTERNER_HPP
#define ABS_INPUT_INTERNER_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Interns the index symbols of a function's `arity` inputs, first to last: `#(arity-1)` down to `#0` (the first input
// of `lams(arity, b)` is `#(arity-1)`, the last `#0`), and returns their ids in that order.
template<typename IInternSymbol>
struct abs_input_interner {
    abs_input_interner(IInternSymbol& intern_symbol);
    std::vector<uint32_t> intern_inputs(size_t arity);
private:
    IInternSymbol& intern_symbol_;
};

#define ABS_INPUT_INTERNER_TEMPLATE template<typename IInternSymbol>
#define ABS_INPUT_INTERNER abs_input_interner<IInternSymbol>

ABS_INPUT_INTERNER_TEMPLATE ABS_INPUT_INTERNER::abs_input_interner(IInternSymbol& intern_symbol)
    : intern_symbol_(intern_symbol) {}

ABS_INPUT_INTERNER_TEMPLATE std::vector<uint32_t> ABS_INPUT_INTERNER::intern_inputs(size_t arity) {
    std::vector<uint32_t> ids;
    ids.reserve(arity);
    for (size_t position = 0; position < arity; ++position)
        ids.push_back(intern_symbol_.intern_symbol("#" + std::to_string(arity - 1 - position)));
    return ids;
}

#undef ABS_INPUT_INTERNER
#undef ABS_INPUT_INTERNER_TEMPLATE

#endif
