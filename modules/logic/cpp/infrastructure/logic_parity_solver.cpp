#include "infrastructure/logic_parity_solver.hpp"
#include <cstdint>
#include <utility>
#include <vector>

std::optional<logic_parity> logic_parity_solver::solve(const logic_truth_table& table) const {
    if (table.width > k_max_width)
        return std::nullopt;
    const uint64_t constant = uint64_t(1) << table.width;
    // each reduced equation: its coefficients (bit width is the constant term), its right-hand side, its pivot bit
    std::vector<std::pair<uint64_t, bool>> reduced;
    std::vector<uint64_t> pivots;
    for (const auto& [input, output] : table.rows) {
        uint64_t row = input | constant;
        bool right_side = output;
        for (size_t equation = 0; equation < reduced.size(); ++equation) {
            const bool holds_pivot = (row & pivots[equation]) != 0;
            if (!holds_pivot)
                continue;
            row ^= reduced[equation].first;
            right_side = right_side != reduced[equation].second;
        }
        const bool dependent = row == 0;
        if (dependent && right_side)
            return std::nullopt;
        if (dependent)
            continue;
        const uint64_t pivot = row & (~row + 1);
        for (size_t equation = 0; equation < reduced.size(); ++equation) {
            const bool holds_pivot = (reduced[equation].first & pivot) != 0;
            if (!holds_pivot)
                continue;
            reduced[equation].first ^= row;
            reduced[equation].second = reduced[equation].second != right_side;
        }
        reduced.emplace_back(row, right_side);
        pivots.push_back(pivot);
    }
    logic_parity parity{.variables = 0, .inverted = false};
    for (size_t equation = 0; equation < reduced.size(); ++equation) {
        if (!reduced[equation].second)
            continue;
        const bool constant_term = pivots[equation] == constant;
        if (constant_term)
            parity.inverted = true;
        else
            parity.variables |= pivots[equation];
    }
    return parity;
}
