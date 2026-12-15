#ifndef CUT_INDEX_HPP
#define CUT_INDEX_HPP

#include <cstddef>
#include <unordered_map>
#include <vector>
#include "value_objects/cut.hpp"

// Cuts kept by their fingerprint's table, so that a cut doing what another does is found without trying each: the
// cuts under one table, and how many are kept in all. A kept cut may since have changed or left the model.
struct cut_index {
    cut_index();
    std::vector<cut> get_cuts(const std::vector<bool>& table) const;
    void set_cuts(const std::vector<bool>& table, std::vector<cut> cuts);
    size_t get_cut_count() const;
    void clear_cuts();
private:
    using map_t = std::unordered_map<std::vector<bool>, std::vector<cut>>;

    map_t cuts_;
    size_t cut_count_;
};

#endif
