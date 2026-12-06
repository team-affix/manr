#include "infrastructure/cut_record_replacer.hpp"

#include <cstddef>
#include <utility>
#include "value_objects/node_id.hpp"

std::vector<record> cut_record_replacer::replace_records(invocation& row, const cut_region& region,
                                                         const planted_call& planted, record call_record) const {
    std::vector<record> taken;
    taken.reserve(region.interior.size());
    for (const node_id inside : region.interior)
        taken.push_back(row.take_record(inside));
    for (size_t index = 0; index < planted.param_nodes.size(); ++index)
        row.place_record(planted.param_nodes[index],
                         record{.output = row.get_arguments().at(index), .steps = 0, .subcalls = {}});
    row.place_record(planted.call_node, std::move(call_record));
    return taken;
}
