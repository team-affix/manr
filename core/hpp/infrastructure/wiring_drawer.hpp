#ifndef WIRING_DRAWER_HPP
#define WIRING_DRAWER_HPP

#include <cstddef>
#include <vector>

// Lists the ways of wiring inputs to a function's params, an input used for several params allowed: every one of them,
// counting with the first param fastest, when there are no more than the most asked for; else that many distinct ones
// spread evenly through that count, by a stride sharing no factor with the input count, so every param's input varies.
// The same arguments always give the same wirings.
struct wiring_drawer {
    wiring_drawer();
    std::vector<std::vector<size_t>> draw_wirings(size_t param_count, size_t input_count, size_t max_wirings) const;
};

#endif
