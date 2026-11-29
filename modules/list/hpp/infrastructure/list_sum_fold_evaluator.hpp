#ifndef LIST_SUM_FOLD_EVALUATOR_HPP
#define LIST_SUM_FOLD_EVALUATOR_HPP

#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/list_sum_fold.hpp"

// The value of a sum fold on an integer list: its base plus the term of every element.
struct list_sum_fold_evaluator {
    integer evaluate(const list_sum_fold& fold, const std::vector<integer>& list) const;
};

#endif
