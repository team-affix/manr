#ifndef CUT_INDEXER_HPP
#define CUT_INDEXER_HPP

#include <algorithm>
#include <cstddef>
#include <deque>
#include <utility>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/wired_cut.hpp"

// The most entries, a cut with one wiring each, the cut index may keep for one number of inputs, unless the caller
// says otherwise: it bounds how long a lookup takes.
inline constexpr size_t k_core_default_index_capacity = 4096;
// The most wirings one cut may be kept with, unless the caller says otherwise: it bounds how much of the index one
// cut can fill.
inline constexpr size_t k_core_default_max_kept_wirings = 100;

// Keeps a cut in the cut index, in the deque of entries with as many inputs, newest first: one entry per distinct
// wiring of its inputs, every one of them if there are few enough, else the wirings of the ranks spread through every
// wiring's rank, the inputs in order first. The same cut always gets the same wirings. Entries of the same cut kept already are dropped first; past the capacity the oldest are.
template<typename IGetCuts, typename ISetCuts, typename ISpreadRanks>
struct cut_indexer {
    cut_indexer(IGetCuts& get_cuts, ISetCuts& set_cuts, ISpreadRanks& spread_ranks,
                size_t capacity = k_core_default_index_capacity,
                size_t max_wirings = k_core_default_max_kept_wirings);
    void index_cut(size_t input_count, const cut& indexed);
private:
    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    ISpreadRanks& spread_ranks_;
    size_t capacity_;
    size_t max_wirings_;
};

#define CUT_INDEXER_TEMPLATE template<typename IGetCuts, typename ISetCuts, typename ISpreadRanks>
#define CUT_INDEXER cut_indexer<IGetCuts, ISetCuts, ISpreadRanks>

CUT_INDEXER_TEMPLATE
CUT_INDEXER::cut_indexer(IGetCuts& get_cuts, ISetCuts& set_cuts, ISpreadRanks& spread_ranks, size_t capacity,
                         size_t max_wirings)
    : get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , spread_ranks_(spread_ranks)
    , capacity_(capacity)
    , max_wirings_(max_wirings) {}

CUT_INDEXER_TEMPLATE
void CUT_INDEXER::index_cut(size_t input_count, const cut& indexed) {
    std::deque<wired_cut> entries;
    for (const wired_cut& entry : get_cuts_.get_cuts(input_count))
        if (entry.cut != indexed) entries.push_back(entry);
    std::vector<size_t> in_order(input_count);
    for (size_t input = 0; input < input_count; ++input)
        in_order[input] = input;
    // input_count!, the count of every wiring, held at a bound far past any most asked for.
    const size_t bound = size_t{1} << 62;
    size_t wiring_count = 1;
    for (size_t factor = 2; factor <= input_count && wiring_count <= bound / factor; ++factor)
        wiring_count *= factor;
    const bool every_wiring = wiring_count <= max_wirings_;
    std::vector<std::vector<size_t>> wirings;
    std::vector<size_t> wiring = in_order;
    for (bool more = true; every_wiring && more; more = std::next_permutation(wiring.begin(), wiring.end()))
        wirings.push_back(wiring);
    const std::vector<size_t> ranks =
        every_wiring ? std::vector<size_t>{} : spread_ranks_.spread_ranks(wiring_count, max_wirings_, input_count);
    for (size_t rank : ranks) {
        // The wiring of the rank: each place in turn takes one of the inputs left, counting in a mixed radix with the
        // first place fastest.
        std::vector<size_t> left = in_order;
        wiring.clear();
        for (size_t place = 0; place < input_count; ++place) {
            const size_t taken = rank % left.size();
            rank /= left.size();
            wiring.push_back(left[taken]);
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(taken));
        }
        wirings.push_back(wiring);
    }
    for (size_t index = wirings.size(); index > 0; --index)
        entries.push_front(wired_cut{.cut = indexed, .wiring = wirings[index - 1]});
    while (entries.size() > capacity_)
        entries.pop_back();
    set_cuts_.set_cuts(input_count, std::move(entries));
}

#undef CUT_INDEXER_TEMPLATE
#undef CUT_INDEXER

#endif
