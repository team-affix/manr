#ifndef ROW_READER_HPP
#define ROW_READER_HPP

#include <utility>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"

// Reads a cut's rows off evaluations of its expression under one trace record, one cut row each, holding every row of
// the evaluation by column: what the cut saw there (the edges' bits, then, if it reads them, the evaluation's
// arguments), what it gave, and the steps its interior took on each row. The order of the inputs read here is the
// order of the cut's signature.
template<typename ICountSteps>
struct row_reader {
    row_reader(ICountSteps& count_steps);
    std::vector<cut_row> read_rows(const cut& read, const cut_region& region, const record& root,
                                   const std::vector<evaluation*>& evaluations) const;
private:
    ICountSteps& count_steps_;
};

#define ROW_READER_TEMPLATE template<typename ICountSteps>
#define ROW_READER row_reader<ICountSteps>

ROW_READER_TEMPLATE
ROW_READER::row_reader(ICountSteps& count_steps)
    : count_steps_(count_steps) {}

ROW_READER_TEMPLATE
std::vector<cut_row> ROW_READER::read_rows(const cut& read, const cut_region& region, const record& root,
                                           const std::vector<evaluation*>& evaluations) const {
    std::vector<cut_row> rows;
    rows.reserve(evaluations.size());
    for (evaluation* const seen_in : evaluations) {
        cut_row row{.evaluation = seen_in,
                    .trace_record = &root,
                    .seen = example_columns{.inputs = columns{.row_count = seen_in->arguments.row_count, .bits = {}},
                                            .output = seen_in->records.at(read.root).outputs},
                    .interior_steps = 0};
        for (const node_id edge : region.edges)
            row.seen.inputs.bits.push_back(seen_in->records.at(edge).outputs);
        if (region.reads_arguments)
            row.seen.inputs.bits.insert(row.seen.inputs.bits.end(), seen_in->arguments.bits.begin(),
                                        seen_in->arguments.bits.end());
        for (const node_id inside : region.interior)
            row.interior_steps += count_steps_.count_steps(seen_in->records.at(inside));
        rows.push_back(std::move(row));
    }
    return rows;
}

#undef ROW_READER_TEMPLATE
#undef ROW_READER

#endif
