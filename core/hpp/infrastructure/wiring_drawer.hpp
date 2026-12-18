#ifndef WIRING_DRAWER_HPP
#define WIRING_DRAWER_HPP

#include <cstddef>
#include <set>
#include <vector>

// Lists the ways of wiring inputs to a function's params, an input used for several params allowed: every one of them,
// counting with the first param fastest, when there are no more than the most asked for; else that many distinct ones,
// each param's input drawn at random, none listed twice.
template<typename IDraw>
struct wiring_drawer {
    wiring_drawer(IDraw& draw);
    std::vector<std::vector<size_t>> draw_wirings(size_t param_count, size_t input_count, size_t max_wirings) const;
private:
    IDraw& draw_;
};

#define WIRING_DRAWER_TEMPLATE template<typename IDraw>
#define WIRING_DRAWER wiring_drawer<IDraw>

WIRING_DRAWER_TEMPLATE
WIRING_DRAWER::wiring_drawer(IDraw& draw)
    : draw_(draw) {}

WIRING_DRAWER_TEMPLATE
std::vector<std::vector<size_t>> WIRING_DRAWER::draw_wirings(size_t param_count, size_t input_count,
                                                             size_t max_wirings) const {
    std::vector<std::vector<size_t>> wirings;
    const bool none = max_wirings == 0 || (input_count == 0 && param_count > 0);
    if (none) return wirings;
    // Whether every wiring fits under the most: input_count to the power param_count, counted until it passes it.
    size_t wiring_count = 1;
    for (size_t param = 0; param < param_count && wiring_count <= max_wirings; ++param)
        wiring_count *= input_count;
    const bool every_wiring = wiring_count <= max_wirings;
    std::vector<size_t> wiring(param_count, 0);
    for (bool more = true; every_wiring && more;) {
        wirings.push_back(wiring);
        // The next wiring, counting in base `input_count`; past the last, none is left.
        size_t place = 0;
        while (place < wiring.size() && ++wiring[place] == input_count)
            wiring[place++] = 0;
        more = place < wiring.size();
    }
    std::set<std::vector<size_t>> drawn;
    while (!every_wiring && wirings.size() < max_wirings) {
        for (size_t param = 0; param < param_count; ++param)
            wiring[param] = draw_.draw(input_count);
        if (drawn.insert(wiring).second) wirings.push_back(wiring);
    }
    return wirings;
}

#undef WIRING_DRAWER_TEMPLATE
#undef WIRING_DRAWER

#endif
