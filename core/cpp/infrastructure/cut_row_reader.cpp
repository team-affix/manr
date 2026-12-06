#include "infrastructure/cut_row_reader.hpp"

#include <utility>
#include "value_objects/node_id.hpp"

std::vector<cut_row> cut_row_reader::read_rows(const cut& read, const cut_region& region,
                                               const std::vector<invocation*>& invocations) const {
    std::vector<cut_row> rows;
    rows.reserve(invocations.size());
    for (invocation* const row : invocations) {
        cut_row row_read{.row = row,
                         .seen = example{.inputs = {}, .output = row->get_record(read.root).output},
                         .freed_steps = 0};
        for (const node_id edge : region.edges)
            row_read.seen.inputs.push_back(row->get_record(edge).output);
        if (region.reads_arguments)
            row_read.seen.inputs.insert(row_read.seen.inputs.end(), row->get_arguments().begin(),
                                        row->get_arguments().end());
        for (const node_id inside : region.interior)
            row_read.freed_steps += row->get_record(inside).steps;
        rows.push_back(std::move(row_read));
    }
    return rows;
}
