#include "infrastructure/list_factor_fold_evaluator.hpp"

integer list_factor_fold_evaluator::evaluate(const list_factor_fold& fold, const std::vector<integer>& list) const {
    integer product = fold.base;
    for (const integer& value : list)
        product *= fold.factors.at(value);
    return product;
}
