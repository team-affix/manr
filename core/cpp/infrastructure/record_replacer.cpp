#include "infrastructure/record_replacer.hpp"

#include <cstddef>
#include <utility>
#include "value_objects/node_id.hpp"

std::vector<record> record_replacer::replace_records(evaluation& replaced, const cut_region& region,
                                                     const cut_call& call, record call_record) const {
    std::vector<record> taken;
    taken.reserve(region.interior.size());
    for (const node_id inside : region.interior) {
        replaced.owners.erase(inside);
        taken.push_back(std::move(replaced.records.extract(inside).mapped()));
    }
    for (size_t index = 0; index < call.param_nodes.size(); ++index)
        replaced.records.emplace(call.param_nodes[index],
                                 record{.outputs = replaced.arguments.bits.at(index), .steps = 0, .evaluations = {}});
    if (!call_record.evaluations.empty()) replaced.owners.insert(call.call_node);
    replaced.records.emplace(call.call_node, std::move(call_record));
    return taken;
}
