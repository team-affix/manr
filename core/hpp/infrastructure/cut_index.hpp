#ifndef CUT_INDEX_HPP
#define CUT_INDEX_HPP

#include <cstddef>
#include <deque>
#include <unordered_map>
#include "value_objects/wired_cut.hpp"

// Cuts kept, each with a way of wiring it, in one deque per number of inputs, newest first, so that the cuts a drawn
// cut could share a helper with are at hand without gathering them. A kept cut may since have changed or left the
// model.
struct cut_index {
    cut_index();
    const std::deque<wired_cut>& get_cuts(size_t input_count) const;
    void set_cuts(size_t input_count, std::deque<wired_cut> cuts);
    void clear();
private:
    using map_t = std::unordered_map<size_t, std::deque<wired_cut>>;

    map_t cuts_;
    std::deque<wired_cut> none_;
};

#endif
