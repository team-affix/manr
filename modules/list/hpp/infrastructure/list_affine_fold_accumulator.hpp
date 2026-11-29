#ifndef LIST_AFFINE_FOLD_ACCUMULATOR_HPP
#define LIST_AFFINE_FOLD_ACCUMULATOR_HPP

#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/list_affine_fold.hpp"

// The value of an affine fold on every suffix of an integer list, longest first: entry i folds list[i..], and the
// last entry is the base.
struct list_affine_fold_accumulator {
    std::vector<integer> accumulate(const list_affine_fold& fold, const std::vector<integer>& list) const;
};

#endif
