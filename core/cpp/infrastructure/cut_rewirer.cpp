#include "infrastructure/cut_rewirer.hpp"
#include <utility>
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

traced_cut cut_rewirer::rewire_cut(const traced_cut& traced, const std::vector<node_id>& wires) const {
    const size_t argument_count = traced.region.reads_arguments ? traced.cut.expression->parameter_count : 0;
    traced_cut rewired{.cut = traced.cut,
                       .region = traced.region,
                       .signature = function_signature{.parameter_count = wires.size() + argument_count},
                       .rows = traced.rows};
    rewired.region.edges = wires;
    for (cut_row& row : rewired.rows) {
        std::vector<bit_column> seen;
        for (const node_id wire : wires)
            seen.push_back(row.evaluation->records.at(wire).outputs);
        if (traced.region.reads_arguments)
            seen.insert(seen.end(), row.evaluation->arguments.bits.begin(), row.evaluation->arguments.bits.end());
        row.seen.inputs.bits = std::move(seen);
    }
    return rewired;
}
