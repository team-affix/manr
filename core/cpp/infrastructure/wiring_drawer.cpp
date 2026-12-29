#include "infrastructure/wiring_drawer.hpp"
#include <numeric>

wiring_drawer::wiring_drawer() {}

std::vector<std::vector<size_t>> wiring_drawer::draw_wirings(size_t param_count, size_t input_count,
                                                             size_t max_wirings) const {
    std::vector<std::vector<size_t>> wirings;
    const bool none = max_wirings == 0 || (input_count == 0 && param_count > 0);
    if (none) return wirings;
    // input_count to the power param_count, the count of every wiring, held at a bound far past any most asked for.
    const size_t bound = size_t{1} << 62;
    size_t wiring_count = 1;
    for (size_t param = 0; param < param_count && wiring_count <= bound / input_count; ++param)
        wiring_count *= input_count;
    const bool every_wiring = wiring_count <= max_wirings;
    const size_t listed_count = every_wiring ? wiring_count : max_wirings;
    size_t stride = every_wiring ? 1 : wiring_count / max_wirings;
    while (std::gcd(stride, input_count) != 1)
        --stride;
    for (size_t index = 0; index < listed_count; ++index) {
        // The wiring of rank index * stride, counting in base `input_count` with the first param fastest.
        size_t rank = index * stride;
        std::vector<size_t> wiring(param_count);
        for (size_t param = 0; param < param_count; ++param) {
            wiring[param] = rank % input_count;
            rank /= input_count;
        }
        wirings.push_back(std::move(wiring));
    }
    return wirings;
}
