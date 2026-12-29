#include "infrastructure/cut_overlap_detector.hpp"

#include <unordered_set>
#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

bool cut_overlap_detector::detect_overlap(const traced_cut& first, const traced_cut& second) const {
    const std::unordered_set<node_id> first_nodes(first.region.interior.begin(), first.region.interior.end());
    for (const node_id inside : second.region.interior) {
        const node::call* const call = std::get_if<node::call>(&second.cut.expression->nodes.at(inside).content);
        const bool leaf = call == nullptr || call->children.empty();
        if (!leaf && first_nodes.contains(inside)) return true;
    }
    for (const node_id edge : second.region.edges)
        if (edge == first.cut.root) return true;
    for (const node_id edge : first.region.edges)
        if (edge == second.cut.root) return true;
    return false;
}
