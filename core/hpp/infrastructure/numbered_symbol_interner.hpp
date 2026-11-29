#ifndef NUMBERED_SYMBOL_INTERNER_HPP
#define NUMBERED_SYMBOL_INTERNER_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Interns the symbols `<prefix>0`, `<prefix>1`, ..., `<prefix>(count - 1)`, in that order, and returns their ids.
template<typename IInternSymbol>
struct numbered_symbol_interner {
    numbered_symbol_interner(IInternSymbol& intern_symbol);
    std::vector<uint32_t> intern_numbered(const std::string& prefix, size_t count);
private:
    IInternSymbol& intern_symbol_;
};

#define NUMBERED_SYMBOL_INTERNER_TEMPLATE template<typename IInternSymbol>
#define NUMBERED_SYMBOL_INTERNER numbered_symbol_interner<IInternSymbol>

NUMBERED_SYMBOL_INTERNER_TEMPLATE NUMBERED_SYMBOL_INTERNER::numbered_symbol_interner(IInternSymbol& intern_symbol)
    : intern_symbol_(intern_symbol) {}

NUMBERED_SYMBOL_INTERNER_TEMPLATE std::vector<uint32_t> NUMBERED_SYMBOL_INTERNER::intern_numbered(
        const std::string& prefix, size_t count) {
    std::vector<uint32_t> ids;
    for (size_t index = 0; index < count; ++index)
        ids.push_back(intern_symbol_.intern_symbol(prefix + std::to_string(index)));
    return ids;
}

#undef NUMBERED_SYMBOL_INTERNER
#undef NUMBERED_SYMBOL_INTERNER_TEMPLATE

#endif
