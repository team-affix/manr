#include "infrastructure/list_sum_fold_evaluator.hpp"

integer list_sum_fold_evaluator::evaluate(const list_sum_fold& fold, const std::vector<integer>& list) const {
    integer total = fold.base;
    for (const integer& value : list)
        total += fold.terms.at(value);
    return total;
}
