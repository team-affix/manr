#ifndef MINIMUM_WIRE_PROPOSER_HPP
#define MINIMUM_WIRE_PROPOSER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <unordered_set>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// How many wires a set may have, how many candidates the sets are made of, and how many wires one search may try to
// add to a set, unless the caller says otherwise.
inline constexpr size_t k_core_default_max_wire_set_size = 5;
inline constexpr size_t k_core_default_wire_pool_size = 32;
inline constexpr size_t k_core_default_max_wire_set_tries = 20000;

// Proposes the smallest set of wires that determines a cut's output on its rows, found by trying every set of one wire,
// then of two, and so on, up to as many as a set may have. The sets are made of a pool: the cut's current wires, then
// the other candidates in the order the ranker gives them (handed the current wires and the arguments read as what is
// already known), as many as the pool holds, then, when the cut reads its expression's arguments, the arguments, which
// it reads anyway and so are left out of the set proposed. A set found among few wires is pinned down by the rows,
// where one made by leaving wires out of a large set one at a time may only tell the rows apart. Proposes nothing when
// no set small enough is found.
template<typename IRankWires, typename IFindReduct>
struct minimum_wire_proposer {
    minimum_wire_proposer(IRankWires& rank_wires, IFindReduct& find_reduct, size_t max_size = k_core_default_max_wire_set_size,
                          size_t pool_size = k_core_default_wire_pool_size,
                          size_t max_tries = k_core_default_max_wire_set_tries);
    std::vector<std::vector<node_id>> propose_wires(const wire_request& request);
private:
    // The bits of one column per row of the cut, laid end to end.
    static bit_column join_columns(const std::vector<const bit_column*>& parts);

    IRankWires& rank_wires_;
    IFindReduct& find_reduct_;
    size_t max_size_;
    size_t pool_size_;
    size_t max_tries_;
};

#define MINIMUM_WIRE_PROPOSER_TEMPLATE template<typename IRankWires, typename IFindReduct>
#define MINIMUM_WIRE_PROPOSER minimum_wire_proposer<IRankWires, IFindReduct>

MINIMUM_WIRE_PROPOSER_TEMPLATE
MINIMUM_WIRE_PROPOSER::minimum_wire_proposer(IRankWires& rank_wires, IFindReduct& find_reduct, size_t max_size,
                                             size_t pool_size, size_t max_tries)
    : rank_wires_(rank_wires)
    , find_reduct_(find_reduct)
    , max_size_(max_size)
    , pool_size_(pool_size)
    , max_tries_(max_tries) {}

MINIMUM_WIRE_PROPOSER_TEMPLATE
std::vector<std::vector<node_id>> MINIMUM_WIRE_PROPOSER::propose_wires(const wire_request& request) {
    const std::vector<cut_row>& rows = *request.rows;
    if (rows.empty()) return {};
    std::vector<const bit_column*> parts(rows.size());
    for (size_t index = 0; index < rows.size(); ++index)
        parts[index] = &rows[index].seen.output;
    const bit_column output = join_columns(parts);
    std::vector<node_id> pool;
    std::unordered_set<node_id> pooled;
    for (const node_id wire : *request.current) {
        if (pool.size() == pool_size_) break;
        if (pooled.insert(wire).second) pool.push_back(wire);
    }
    std::vector<node_id> others;
    for (const node_id candidate : *request.candidates)
        if (!pooled.contains(candidate)) others.push_back(candidate);
    std::vector<bit_column> columns;
    for (const node_id wire : pool) {
        for (size_t index = 0; index < rows.size(); ++index)
            parts[index] = &rows[index].evaluation->records.at(wire).outputs;
        columns.push_back(join_columns(parts));
    }
    const size_t argument_count = request.reads_arguments ? rows.front().evaluation->arguments.bits.size() : 0;
    std::vector<bit_column> arguments;
    for (size_t argument = 0; argument < argument_count; ++argument) {
        for (size_t index = 0; index < rows.size(); ++index)
            parts[index] = &rows[index].evaluation->arguments.bits.at(argument);
        arguments.push_back(join_columns(parts));
    }
    std::vector<bit_column> other_columns;
    for (const node_id wire : others) {
        for (size_t index = 0; index < rows.size(); ++index)
            parts[index] = &rows[index].evaluation->records.at(wire).outputs;
        other_columns.push_back(join_columns(parts));
    }
    std::vector<const bit_column*> given;
    for (const bit_column& column : columns)
        given.push_back(&column);
    for (const bit_column& column : arguments)
        given.push_back(&column);
    std::vector<const bit_column*> ranked_columns;
    for (const bit_column& column : other_columns)
        ranked_columns.push_back(&column);
    for (const size_t index : rank_wires_.rank_wires(given, ranked_columns, output, pool_size_ - pool.size())) {
        pool.push_back(others[index]);
        columns.push_back(other_columns[index]);
    }
    for (bit_column& column : arguments)
        columns.push_back(std::move(column));
    std::vector<const bit_column*> pointed;
    for (const bit_column& column : columns)
        pointed.push_back(&column);
    for (size_t size = 0; size <= max_size_; ++size) {
        const std::optional<std::vector<size_t>> found = find_reduct_.find_reduct(pointed, output, size, max_tries_);
        if (!found.has_value()) continue;
        std::vector<node_id> wires;
        for (const size_t index : found.value())
            if (index < pool.size()) wires.push_back(pool[index]);
        return {wires};
    }
    return {};
}

MINIMUM_WIRE_PROPOSER_TEMPLATE
bit_column MINIMUM_WIRE_PROPOSER::join_columns(const std::vector<const bit_column*>& parts) {
    if (parts.size() == 1) return *parts.front();
    std::vector<bool> bits;
    for (const bit_column* const part : parts)
        for (size_t row = 0; row < part->row_count; ++row)
            bits.push_back(((part->words[row / 64] >> (row % 64)) & 1) != 0);
    return bit_column::pack(bits);
}

#undef MINIMUM_WIRE_PROPOSER_TEMPLATE
#undef MINIMUM_WIRE_PROPOSER

#endif
