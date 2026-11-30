#include "infrastructure/logic_cover_finder.hpp"
#include <bit>
#include <iterator>
#include <utility>

logic_cover_finder::logic_cover_finder(size_t max_cover_width)
    : max_cover_width_(max_cover_width) {}

std::vector<logic_implicant> logic_cover_finder::find_cover(const logic_truth_table& table, bool output) const {
    std::vector<logic_implicant> cover;
    if (table.width > max_cover_width_)
        return cover;
    std::set<uint64_t> uncovered;
    for (const auto& [input, value] : table.rows) {
        if (value != output)
            continue;
        uncovered.insert(input);
    }
    if (uncovered.empty())
        return cover;
    const std::set<logic_implicant> primes = find_primes(table, output);
    // essential primes: the only prime covering some row
    for (const uint64_t row : std::set<uint64_t>(uncovered)) {
        const logic_implicant* covering_prime = nullptr;
        size_t covering_count = 0;
        for (const logic_implicant& prime : primes) {
            const bool covers = (row & prime.mask) == prime.bits;
            if (!covers)
                continue;
            ++covering_count;
            covering_prime = &prime;
        }
        const bool essential = covering_count == 1;
        if (!essential || !uncovered.contains(row))
            continue;
        cover.push_back(*covering_prime);
        for (auto other = uncovered.begin(); other != uncovered.end();) {
            const bool covered = (*other & covering_prime->mask) == covering_prime->bits;
            other = covered ? uncovered.erase(other) : std::next(other);
        }
    }
    while (!uncovered.empty()) {
        const logic_implicant* best = nullptr;
        size_t best_covered_count = 0;
        for (const logic_implicant& prime : primes) {
            size_t covered_count = 0;
            for (const uint64_t row : uncovered) {
                const bool covered = (row & prime.mask) == prime.bits;
                covered_count += covered ? 1 : 0;
            }
            const bool better = covered_count > best_covered_count
                                || (covered_count == best_covered_count && covered_count > 0
                                    && std::popcount(prime.mask) < std::popcount(best->mask));
            if (!better)
                continue;
            best = &prime;
            best_covered_count = covered_count;
        }
        cover.push_back(*best);
        for (auto row = uncovered.begin(); row != uncovered.end();) {
            const bool covered = (*row & best->mask) == best->bits;
            row = covered ? uncovered.erase(row) : std::next(row);
        }
    }
    return cover;
}

// Merges implicants that differ in exactly one cared variable until nothing merges; the ones never merged are prime.
std::set<logic_implicant> logic_cover_finder::find_primes(const logic_truth_table& table, bool output) const {
    const uint64_t full = (uint64_t(1) << table.width) - 1;
    std::set<logic_implicant> current;
    for (uint64_t input = 0; input <= full; ++input) {
        const auto row = table.rows.find(input);
        const bool allowed = row == table.rows.end() || row->second == output;
        if (!allowed)
            continue;
        current.insert(logic_implicant{.mask = full, .bits = input});
    }
    std::set<logic_implicant> primes;
    while (!current.empty()) {
        std::set<logic_implicant> merged;
        std::set<logic_implicant> used;
        for (const logic_implicant& implicant : current)
            for (size_t position = 0; position < table.width; ++position) {
                const uint64_t bit = uint64_t(1) << position;
                const bool cared = (implicant.mask & bit) != 0;
                if (!cared)
                    continue;
                const logic_implicant partner{.mask = implicant.mask, .bits = implicant.bits ^ bit};
                if (!current.contains(partner))
                    continue;
                used.insert(implicant);
                merged.insert(logic_implicant{.mask = implicant.mask & ~bit, .bits = implicant.bits & ~bit});
            }
        for (const logic_implicant& implicant : current) {
            if (used.contains(implicant))
                continue;
            primes.insert(implicant);
        }
        current = std::move(merged);
    }
    return primes;
}
