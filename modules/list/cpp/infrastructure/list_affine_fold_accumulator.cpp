#include "infrastructure/list_affine_fold_accumulator.hpp"

#include <cstddef>

std::vector<integer> list_affine_fold_accumulator::accumulate(const list_affine_fold& fold,
                                                              const std::vector<integer>& list) const {
    std::vector<integer> accumulators(list.size() + 1);
    accumulators[list.size()] = fold.base;
    for (size_t index = list.size(); index-- > 0;) {
        integer step = 0;
        for (size_t exponent = fold.coefficients.size(); exponent-- > 0;)
            step = step * list[index] + fold.coefficients[exponent];
        accumulators[index] = step + fold.multiplier * accumulators[index + 1];
    }
    return accumulators;
}
