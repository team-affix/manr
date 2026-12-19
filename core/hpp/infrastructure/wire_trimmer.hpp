#ifndef WIRE_TRIMMER_HPP
#define WIRE_TRIMMER_HPP

#include <cstddef>
#include <numeric>
#include <utility>
#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// Trims a set of wires that suffices for a cut: each wire, in a random order, is left out if the others still
// suffice. What is left suffices, and no one of its wires can be left out; the wires keep their order.
template<typename IDraw, typename ITestSufficiency>
struct wire_trimmer {
    wire_trimmer(IDraw& draw, ITestSufficiency& test_sufficiency);
    std::vector<node_id> trim_wires(const wire_request& request, const std::vector<node_id>& wires);
private:
    IDraw& draw_;
    ITestSufficiency& test_sufficiency_;
};

#define WIRE_TRIMMER_TEMPLATE template<typename IDraw, typename ITestSufficiency>
#define WIRE_TRIMMER wire_trimmer<IDraw, ITestSufficiency>

WIRE_TRIMMER_TEMPLATE
WIRE_TRIMMER::wire_trimmer(IDraw& draw, ITestSufficiency& test_sufficiency)
    : draw_(draw)
    , test_sufficiency_(test_sufficiency) {}

WIRE_TRIMMER_TEMPLATE
std::vector<node_id> WIRE_TRIMMER::trim_wires(const wire_request& request, const std::vector<node_id>& wires) {
    std::vector<size_t> order(wires.size());
    std::iota(order.begin(), order.end(), size_t{0});
    for (size_t index = order.size(); index > 1; --index)
        std::swap(order[index - 1], order[draw_.draw(index)]);
    std::vector<bool> kept(wires.size(), true);
    for (const size_t left_out : order) {
        kept[left_out] = false;
        std::vector<node_id> trial;
        for (size_t index = 0; index < wires.size(); ++index)
            if (kept[index]) trial.push_back(wires[index]);
        if (!test_sufficiency_.test_sufficiency(request, trial)) kept[left_out] = true;
    }
    std::vector<node_id> trimmed;
    for (size_t index = 0; index < wires.size(); ++index)
        if (kept[index]) trimmed.push_back(wires[index]);
    return trimmed;
}

#undef WIRE_TRIMMER_TEMPLATE
#undef WIRE_TRIMMER

#endif
