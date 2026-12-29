#ifndef WIRING_DRAWER_HPP
#define WIRING_DRAWER_HPP

#include <cstddef>
#include <utility>
#include <vector>

// Lists the ways of wiring inputs to a function's params, an input used for several params allowed: the wirings of the
// ranks spread through the count of every wiring, no more than the most asked for, a rank read in the base of the
// input count with the first param fastest. The same arguments always give the same wirings.
template<typename ISpreadRanks>
struct wiring_drawer {
    wiring_drawer(ISpreadRanks& spread_ranks);
    std::vector<std::vector<size_t>> draw_wirings(size_t param_count, size_t input_count, size_t max_wirings) const;
private:
    ISpreadRanks& spread_ranks_;
};

#define WIRING_DRAWER_TEMPLATE template<typename ISpreadRanks>
#define WIRING_DRAWER wiring_drawer<ISpreadRanks>

WIRING_DRAWER_TEMPLATE
WIRING_DRAWER::wiring_drawer(ISpreadRanks& spread_ranks)
    : spread_ranks_(spread_ranks) {}

WIRING_DRAWER_TEMPLATE
std::vector<std::vector<size_t>> WIRING_DRAWER::draw_wirings(size_t param_count, size_t input_count,
                                                             size_t max_wirings) const {
    std::vector<std::vector<size_t>> wirings;
    const bool none = max_wirings == 0 || (input_count == 0 && param_count > 0);
    if (none) return wirings;
    // input_count to the power param_count, the count of every wiring, held at a bound far past any most asked for.
    const size_t bound = size_t{1} << 62;
    size_t wiring_count = 1;
    for (size_t param = 0; param < param_count && wiring_count <= bound / input_count; ++param)
        wiring_count *= input_count;
    for (size_t rank : spread_ranks_.spread_ranks(wiring_count, max_wirings, input_count)) {
        std::vector<size_t> wiring(param_count);
        for (size_t param = 0; param < param_count; ++param) {
            wiring[param] = rank % input_count;
            rank /= input_count;
        }
        wirings.push_back(std::move(wiring));
    }
    return wirings;
}

#undef WIRING_DRAWER_TEMPLATE
#undef WIRING_DRAWER

#endif
