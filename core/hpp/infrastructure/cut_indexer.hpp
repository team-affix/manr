#ifndef CUT_INDEXER_HPP
#define CUT_INDEXER_HPP

#include <cstddef>
#include <deque>
#include <utility>
#include "value_objects/cut.hpp"

// The most cuts the cut index may keep for one number of inputs, unless the caller says otherwise.
inline constexpr size_t k_core_default_index_capacity = 256;

// Keeps a cut in the cut index, in the deque of cuts with as many inputs, newest first; past the capacity the oldest is
// dropped, so a lookup tries a bounded number of cuts. A cut kept already moves to the front.
template<typename IGetCuts, typename ISetCuts>
struct cut_indexer {
    cut_indexer(IGetCuts& get_cuts, ISetCuts& set_cuts, size_t capacity = k_core_default_index_capacity);
    void index_cut(size_t input_count, const cut& indexed);
private:
    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    size_t capacity_;
};

#define CUT_INDEXER_TEMPLATE template<typename IGetCuts, typename ISetCuts>
#define CUT_INDEXER cut_indexer<IGetCuts, ISetCuts>

CUT_INDEXER_TEMPLATE
CUT_INDEXER::cut_indexer(IGetCuts& get_cuts, ISetCuts& set_cuts, size_t capacity)
    : get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , capacity_(capacity) {}

CUT_INDEXER_TEMPLATE
void CUT_INDEXER::index_cut(size_t input_count, const cut& indexed) {
    std::deque<cut> cuts = get_cuts_.get_cuts(input_count);
    std::erase(cuts, indexed);
    cuts.push_front(indexed);
    while (cuts.size() > capacity_)
        cuts.pop_back();
    set_cuts_.set_cuts(input_count, std::move(cuts));
}

#undef CUT_INDEXER_TEMPLATE
#undef CUT_INDEXER

#endif
