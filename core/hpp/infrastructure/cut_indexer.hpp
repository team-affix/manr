#ifndef CUT_INDEXER_HPP
#define CUT_INDEXER_HPP

#include <algorithm>
#include <cstddef>
#include <deque>
#include <set>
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
// wiring of its inputs, every one of them if there are few enough, else the inputs in order and then distinct ones
// drawn at random. Entries of the same cut kept already are dropped first; past the capacity the oldest are.
template<typename IGetCuts, typename ISetCuts, typename IDraw>
struct cut_indexer {
    cut_indexer(IGetCuts& get_cuts, ISetCuts& set_cuts, IDraw& draw,
                size_t capacity = k_core_default_index_capacity,
                size_t max_wirings = k_core_default_max_kept_wirings);
    void index_cut(size_t input_count, const cut& indexed);
private:
    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    IDraw& draw_;
    size_t capacity_;
    size_t max_wirings_;
};

#define CUT_INDEXER_TEMPLATE template<typename IGetCuts, typename ISetCuts, typename IDraw>
#define CUT_INDEXER cut_indexer<IGetCuts, ISetCuts, IDraw>

CUT_INDEXER_TEMPLATE
CUT_INDEXER::cut_indexer(IGetCuts& get_cuts, ISetCuts& set_cuts, IDraw& draw, size_t capacity, size_t max_wirings)
    : get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , draw_(draw)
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
    // Whether every wiring fits under the most: input_count! counted until it passes it.
    size_t wiring_count = 1;
    for (size_t factor = 2; factor <= input_count && wiring_count <= max_wirings_; ++factor)
        wiring_count *= factor;
    const bool every_wiring = wiring_count <= max_wirings_;
    std::vector<std::vector<size_t>> wirings;
    std::vector<size_t> wiring = in_order;
    for (bool more = true; every_wiring && more; more = std::next_permutation(wiring.begin(), wiring.end()))
        wirings.push_back(wiring);
    std::set<std::vector<size_t>> drawn;
    for (wiring = in_order; !every_wiring && wirings.size() < max_wirings_;) {
        if (drawn.insert(wiring).second) wirings.push_back(wiring);
        if (wirings.size() == max_wirings_) break;
        wiring = in_order;
        for (size_t place = input_count; place > 1; --place)
            std::swap(wiring[place - 1], wiring[draw_.draw(place)]);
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
