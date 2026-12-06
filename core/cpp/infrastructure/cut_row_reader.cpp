#include "infrastructure/cut_row_reader.hpp"

#include <unordered_set>
#include <utility>
#include "value_objects/call_site.hpp"
#include "value_objects/node_id.hpp"

std::vector<cut_row> cut_row_reader::read_rows(const cut& read, const cut_region& region,
                                               const std::vector<invocation*>& invocations) const {
    const std::unordered_set<node_id> interior(region.interior.begin(), region.interior.end());
    std::vector<cut_row> rows;
    for (invocation* const row : invocations) {
        invocation* root = row;
        bool removed = false;
        while (!removed && root->get_site().caller != nullptr) {
            const call_site& site = root->get_site();
            removed = site.caller->get_callee().get() == read.body && interior.contains(site.node);
            root = site.caller;
        }
        if (removed) continue;

        cut_row made{.row = row,
                     .root = root,
                     .seen = example{.inputs = {}, .output = row->get_record(read.root).output},
                     .freed_steps = 0};
        for (const node_id edge : region.edges)
            made.seen.inputs.push_back(row->get_record(edge).output);
        if (region.reads_arguments)
            made.seen.inputs.insert(made.seen.inputs.end(), row->get_arguments().begin(),
                                    row->get_arguments().end());
        for (const node_id inside : region.interior)
            made.freed_steps += row->get_record(inside).steps;
        rows.push_back(std::move(made));
    }
    return rows;
}
