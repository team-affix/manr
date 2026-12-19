#ifndef SUFFICIENCY_TESTER_HPP
#define SUFFICIENCY_TESTER_HPP

#include <cstddef>
#include <cstdint>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// Tests whether a set of wires suffices for a cut: whether, on the cut's rows, no two rows agree on every wire (and on
// the expression's arguments, if the cut reads them) yet differ in what the cut gave. Then some function of the
// wires gives the cut's output on every row, and over bits one can always be built. The rows are split into groups
// that agree on the wires read so far, one wire at a time; at the end each group must give one output.
template<typename IReadBit>
struct sufficiency_tester {
    sufficiency_tester(IReadBit& read_bit);
    bool test_sufficiency(const wire_request& request, const std::vector<node_id>& wires) const;
private:
    // Splits every group by one column, each row's bit read from its evaluation's column.
    void split_groups(const std::vector<const bit_column*>& read, std::vector<uint32_t>& groups,
                      size_t& group_count) const;

    IReadBit& read_bit_;
};

#define SUFFICIENCY_TESTER_TEMPLATE template<typename IReadBit>
#define SUFFICIENCY_TESTER sufficiency_tester<IReadBit>

SUFFICIENCY_TESTER_TEMPLATE
SUFFICIENCY_TESTER::sufficiency_tester(IReadBit& read_bit)
    : read_bit_(read_bit) {}

SUFFICIENCY_TESTER_TEMPLATE
bool SUFFICIENCY_TESTER::test_sufficiency(const wire_request& request, const std::vector<node_id>& wires) const {
    const std::vector<cut_row>& rows = *request.rows;
    size_t row_count = 0;
    for (const cut_row& row : rows) row_count += row.seen.output.row_count;
    std::vector<uint32_t> groups(row_count, 0);
    size_t group_count = row_count == 0 ? 0 : 1;
    std::vector<const bit_column*> read(rows.size());
    for (const node_id wire : wires) {
        for (size_t index = 0; index < rows.size(); ++index)
            read[index] = &rows[index].evaluation->records.at(wire).outputs;
        split_groups(read, groups, group_count);
    }
    const size_t argument_count =
        request.reads_arguments && !rows.empty() ? rows.front().evaluation->arguments.bits.size() : 0;
    for (size_t argument = 0; argument < argument_count; ++argument) {
        for (size_t index = 0; index < rows.size(); ++index)
            read[index] = &rows[index].evaluation->arguments.bits.at(argument);
        split_groups(read, groups, group_count);
    }
    if (group_count == row_count) return true;
    // Each group's output: 0 or 1 once seen, 2 before.
    std::vector<uint8_t> outputs(group_count, 2);
    size_t place = 0;
    for (const cut_row& row : rows) {
        for (size_t bit = 0; bit < row.seen.output.row_count; ++bit, ++place) {
            const uint8_t given = read_bit_.read_bit(row.seen.output, bit) ? 1 : 0;
            uint8_t& kept = outputs[groups[place]];
            if (kept == 2) kept = given;
            if (kept != given) return false;
        }
    }
    return true;
}

SUFFICIENCY_TESTER_TEMPLATE
void SUFFICIENCY_TESTER::split_groups(const std::vector<const bit_column*>& read, std::vector<uint32_t>& groups,
                                      size_t& group_count) const {
    std::vector<uint32_t> renumbered(group_count * 2, UINT32_MAX);
    uint32_t next = 0;
    size_t place = 0;
    for (const bit_column* const column : read) {
        for (size_t bit = 0; bit < column->row_count; ++bit, ++place) {
            const size_t key = size_t{groups[place]} * 2 + (read_bit_.read_bit(*column, bit) ? 1 : 0);
            if (renumbered[key] == UINT32_MAX) renumbered[key] = next++;
            groups[place] = renumbered[key];
        }
    }
    group_count = next;
}

#undef SUFFICIENCY_TESTER_TEMPLATE
#undef SUFFICIENCY_TESTER

#endif
