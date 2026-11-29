#ifndef LIST_FACTOR_FOLD_EVALUATOR_HPP
#define LIST_FACTOR_FOLD_EVALUATOR_HPP

#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/list_factor_fold.hpp"

// The value of a factor fold on an integer list: its base times the factor of every element.
struct list_factor_fold_evaluator {
    integer evaluate(const list_factor_fold& fold, const std::vector<integer>& list) const;
};

#endif
