#ifndef CUT_INDEXER_HPP
#define CUT_INDEXER_HPP

#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/fingerprint.hpp"

// The most cuts the cut index may keep, unless the caller says otherwise.
inline constexpr size_t k_core_default_index_capacity = 4096;

// Keeps a cut in the cut index under its fingerprint's table. An index that is full is emptied first: what it kept
// goes stale as the model changes, and a search that runs for days must not grow it without end.
template<typename IGetCutCount, typename IClearCuts, typename IGetCuts, typename ISetCuts>
struct cut_indexer {
    cut_indexer(IGetCutCount& get_cut_count, IClearCuts& clear_cuts, IGetCuts& get_cuts, ISetCuts& set_cuts,
                size_t capacity = k_core_default_index_capacity);
    void index_cut(const fingerprint& print, const cut& indexed);
private:
    IGetCutCount& get_cut_count_;
    IClearCuts& clear_cuts_;
    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    size_t capacity_;
};

#define CUT_INDEXER_TEMPLATE template<typename IGetCutCount, typename IClearCuts, typename IGetCuts, typename ISetCuts>
#define CUT_INDEXER cut_indexer<IGetCutCount, IClearCuts, IGetCuts, ISetCuts>

CUT_INDEXER_TEMPLATE
CUT_INDEXER::cut_indexer(IGetCutCount& get_cut_count, IClearCuts& clear_cuts, IGetCuts& get_cuts,
                         ISetCuts& set_cuts, size_t capacity)
    : get_cut_count_(get_cut_count)
    , clear_cuts_(clear_cuts)
    , get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , capacity_(capacity) {}

CUT_INDEXER_TEMPLATE
void CUT_INDEXER::index_cut(const fingerprint& print, const cut& indexed) {
    if (get_cut_count_.get_cut_count() >= capacity_) clear_cuts_.clear_cuts();
    std::vector<cut> cuts = get_cuts_.get_cuts(print.table);
    cuts.push_back(indexed);
    set_cuts_.set_cuts(print.table, std::move(cuts));
}

#undef CUT_INDEXER_TEMPLATE
#undef CUT_INDEXER

#endif
