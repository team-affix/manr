#ifndef MINIMUM_REDUCT_FINDER_HPP
#define MINIMUM_REDUCT_FINDER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "value_objects/bit_column.hpp"

// How many wires a search may try to add to a set, unless the caller says otherwise.
inline constexpr size_t k_core_default_max_reduct_tries = 200000;

// Finds a set of exactly `size` of the given wires that determines an output: no two rows agree on every wire of the
// set yet differ in the output. Sets are tried in order (the first wires first), and the first that determines the
// output is given as indices into the wires, in order; nothing when none does. The rows are kept as packed masks of
// rows that agree on the wires chosen so far; a mask whose rows all give one output is dropped, since no further wire
// can make it disagree, and the set is found when no mask is left. A search that has tried to add as many wires as
// it may gives up and finds nothing.
struct minimum_reduct_finder {
    minimum_reduct_finder();
    std::optional<std::vector<size_t>> find_reduct(const std::vector<const bit_column*>& wires,
                                                   const bit_column& output, size_t size,
                                                   size_t max_tries = k_core_default_max_reduct_tries) const;
private:
    using mask_t = std::vector<uint64_t>;

    // Chooses the next wire from `first` on, splitting every mask by it. Recursive: one level per wire chosen.
    bool choose_wires(const std::vector<const bit_column*>& wires, const bit_column& output, size_t size,
                      size_t first, const std::vector<mask_t>& masks, std::vector<size_t>& chosen,
                      size_t& tries_left) const;
    // Whether the mask's rows give both outputs.
    static bool test_mixed(const mask_t& mask, const bit_column& output);
};

#endif
