#include "infrastructure/rank_spreader.hpp"
#include <numeric>

rank_spreader::rank_spreader() {}

std::vector<size_t> rank_spreader::spread_ranks(size_t rank_count, size_t max_ranks, size_t first_radix) const {
    std::vector<size_t> ranks;
    if (max_ranks == 0) return ranks;
    const bool every_rank = rank_count <= max_ranks;
    const size_t spread_count = every_rank ? rank_count : max_ranks;
    size_t stride = every_rank ? 1 : rank_count / max_ranks;
    while (std::gcd(stride, first_radix) != 1)
        --stride;
    for (size_t index = 0; index < spread_count; ++index)
        ranks.push_back(index * stride);
    return ranks;
}
