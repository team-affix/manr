#ifndef RANK_SPREADER_HPP
#define RANK_SPREADER_HPP

#include <cstddef>
#include <vector>

// Spreads ranks evenly through a count of them: every rank, in order, when there are no more than the most asked for;
// else that many, from 0 and a stride apart. The stride is the count over the most, made smaller until it shares no
// factor with the radix of a rank's first digit, so that digit varies from one rank to the next. The same arguments
// always give the same ranks.
struct rank_spreader {
    rank_spreader();
    std::vector<size_t> spread_ranks(size_t rank_count, size_t max_ranks, size_t first_radix) const;
};

#endif
