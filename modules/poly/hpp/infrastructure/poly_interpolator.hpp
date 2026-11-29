#ifndef POLY_INTERPOLATOR_HPP
#define POLY_INTERPOLATOR_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/poly_interpolant.hpp"
#include "value_objects/poly_polynomial.hpp"
#include "value_objects/poly_sample.hpp"
#include "value_objects/rational.hpp"

constexpr size_t k_poly_fit_default_max_unknowns = 84;

// Exact polynomial interpolation over the integers, in any number of variables. For total degree d the unknowns are
// the coefficients of every monomial of degree <= d. Samples are taken in order from a starting index (wrapping),
// skipping any that add no new constraint (Gauss-Jordan elimination over the rationals), until every coefficient is
// pinned. Only integer coefficients make a polynomial. A sample's i-th input is the i-th variable, as the injected
// monomial evaluator binds them.
template<typename IEvaluateMonomial>
struct poly_interpolator {
    poly_interpolator(IEvaluateMonomial& evaluate_monomial,
                      std::vector<uint32_t> variables,
                      size_t max_unknowns = k_poly_fit_default_max_unknowns);
    // Nothing when there are more unknowns than the limit, too few samples to also check one beyond them, the
    // samples run out first, or a coefficient is a proper fraction.
    std::optional<poly_interpolant> interpolate(const std::vector<poly_sample>& samples, size_t degree,
                                                size_t start) const;
private:
    size_t count_monomials(size_t degree) const;
    void extend_monomials(size_t index, size_t remaining, poly_monomial& current,
                          std::vector<poly_monomial>& out) const;

    IEvaluateMonomial& evaluate_monomial_;
    std::vector<uint32_t> sorted_variables_;    // in id order, as monomials list their powers
    size_t max_unknowns_;
};

#define POLY_INTERPOLATOR_TEMPLATE template<typename IEvaluateMonomial>
#define POLY_INTERPOLATOR          poly_interpolator<IEvaluateMonomial>

POLY_INTERPOLATOR_TEMPLATE POLY_INTERPOLATOR::poly_interpolator(IEvaluateMonomial& evaluate_monomial,
                                                                std::vector<uint32_t> variables,
                                                                size_t max_unknowns)
    : evaluate_monomial_(evaluate_monomial)
    , sorted_variables_(std::move(variables))
    , max_unknowns_(max_unknowns) {
    std::sort(sorted_variables_.begin(), sorted_variables_.end());
}

POLY_INTERPOLATOR_TEMPLATE std::optional<poly_interpolant> POLY_INTERPOLATOR::interpolate(
    const std::vector<poly_sample>& samples, size_t degree, size_t start) const {
    const size_t unknowns = count_monomials(degree);
    const bool checkable = unknowns + 1 <= samples.size();
    if (unknowns > max_unknowns_ || !checkable)
        return std::nullopt;
    std::vector<poly_monomial> monomials;
    poly_monomial current;
    extend_monomials(0, degree, current, monomials);
    // each basis row is the coefficients then the output, with a 1 at its pivot and 0 at every other pivot
    std::vector<std::vector<rational>> basis;
    std::vector<size_t> pivots;
    for (size_t offset = 0; offset < samples.size() && basis.size() < unknowns; ++offset) {
        const poly_sample& sample = samples[(start + offset) % samples.size()];
        std::vector<rational> row;
        row.reserve(unknowns + 1);
        for (const poly_monomial& monomial : monomials)
            row.push_back(rational(evaluate_monomial_.evaluate_monomial(monomial, sample.inputs)));
        row.push_back(rational(sample.output));
        for (size_t member = 0; member < basis.size(); ++member) {
            const rational scale = row[pivots[member]];
            if (scale == 0)
                continue;
            for (size_t column = 0; column <= unknowns; ++column)
                row[column] -= scale * basis[member][column];
        }
        size_t pivot = 0;
        while (pivot < unknowns && row[pivot] == 0)
            ++pivot;
        if (pivot == unknowns)
            continue;
        const rational lead = row[pivot];
        for (rational& value : row)
            value /= lead;
        for (std::vector<rational>& member : basis) {
            const rational scale = member[pivot];
            if (scale == 0)
                continue;
            for (size_t column = 0; column <= unknowns; ++column)
                member[column] -= scale * row[column];
        }
        basis.push_back(std::move(row));
        pivots.push_back(pivot);
    }
    if (basis.size() < unknowns)
        return std::nullopt;
    poly_interpolant interpolant{.polynomial = {}, .unknowns = unknowns};
    for (size_t member = 0; member < basis.size(); ++member) {
        const rational& value = basis[member][unknowns];
        if (boost::multiprecision::denominator(value) != 1)
            return std::nullopt;
        if (value == 0)
            continue;
        interpolant.polynomial.terms.emplace(monomials[pivots[member]], boost::multiprecision::numerator(value));
    }
    return interpolant;
}

// The number of monomials in the variables of total degree <= degree: C(variables + degree, degree), without
// building them.
POLY_INTERPOLATOR_TEMPLATE size_t POLY_INTERPOLATOR::count_monomials(size_t degree) const {
    size_t count = 1;
    for (size_t step = 1; step <= degree; ++step) {
        count = count * (sorted_variables_.size() + step) / step;
        if (count > max_unknowns_)
            return count;
    }
    return count;
}

// Appends every monomial in sorted_variables_[index..] of total degree <= remaining, times `current`.
POLY_INTERPOLATOR_TEMPLATE void POLY_INTERPOLATOR::extend_monomials(
    size_t index, size_t remaining, poly_monomial& current, std::vector<poly_monomial>& out) const {
    if (index == sorted_variables_.size()) {
        out.push_back(current);
        return;
    }
    extend_monomials(index + 1, remaining, current, out);
    for (uint32_t exponent = 1; exponent <= remaining; ++exponent) {
        current.powers.push_back(poly_power{.variable = sorted_variables_[index], .exponent = exponent});
        extend_monomials(index + 1, remaining - exponent, current, out);
        current.powers.pop_back();
    }
}

#undef POLY_INTERPOLATOR
#undef POLY_INTERPOLATOR_TEMPLATE

#endif
