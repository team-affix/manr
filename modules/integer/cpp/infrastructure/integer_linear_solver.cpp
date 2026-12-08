#include "infrastructure/integer_linear_solver.hpp"

#include <cstddef>
#include <utility>

std::optional<std::vector<integer_linear_solver::rational>> integer_linear_solver::solve_linear(
    std::vector<std::vector<rational>> equations) const {
    if (equations.empty()) return std::vector<rational>{};
    const size_t unknown_count = equations.front().size() - 1;
    std::vector<size_t> pivot_columns;
    size_t pivot_row = 0;
    for (size_t column = 0; column < unknown_count && pivot_row < equations.size(); ++column) {
        size_t found = pivot_row;
        while (found < equations.size() && equations[found][column] == 0)
            ++found;
        if (found == equations.size()) continue;
        std::swap(equations[pivot_row], equations[found]);
        const rational pivot = equations[pivot_row][column];
        for (rational& entry : equations[pivot_row])
            entry /= pivot;
        for (size_t row = 0; row < equations.size(); ++row) {
            const rational factor = equations[row][column];
            if (row == pivot_row || factor == 0) continue;
            for (size_t entry = column; entry <= unknown_count; ++entry)
                equations[row][entry] -= factor * equations[pivot_row][entry];
        }
        pivot_columns.push_back(column);
        ++pivot_row;
    }
    for (size_t row = pivot_row; row < equations.size(); ++row)
        if (equations[row][unknown_count] != 0) return std::nullopt;
    std::vector<rational> solution(unknown_count, rational(0));
    for (size_t row = 0; row < pivot_columns.size(); ++row)
        solution[pivot_columns[row]] = equations[row][unknown_count];
    return solution;
}
