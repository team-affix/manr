#ifndef POLY_FACTOR_DETECTOR_HPP
#define POLY_FACTOR_DETECTOR_HPP

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/poly_polynomial.hpp"
#include "value_objects/poly_symbols.hpp"
#include "value_objects/rewrite.hpp"

constexpr size_t k_poly_default_max_factor_candidates = 128;
constexpr size_t k_poly_default_max_constant_divisors = 16;
constexpr uint64_t k_poly_default_max_constant_divisor = 1000;

// Detector: factors a subterm as `d * (p / d)`. Detection decides: for each candidate divisor (at most
// `max_factor_candidates` examined), the cheap division screener rejects most; survivors get the exact division and an
// exact render-cost check. Only a d that divides p, leaves a nontrivial quotient, and gives a result no larger than
// the subterm becomes a rewrite. The rewrite only builds it. Candidates:
//   content      gcd of the coefficients times the monomial every term shares: 6x^2y + 9xy^2 -> 3xy(2x + 3y)
//   roots        a*v + c for each variable v, a in {1, 2, 3}, c = +-1, 2, 3 and +- the constant term's divisors
//                (the rational root theorem, for monic and near-monic factors): x^3 + 6x^2 + 11x + 6 -> (x+1)(...)
//   pairs        v +- w, v +- 2w, 2v +- w over pairs of variables: x^2 - y^2 + x + y -> (x + y)(x - y + 1)
//   restriction  multivariate linear factors with any coefficients, from the roots of each one-variable
//                restriction (`IFindLinearFactors`): ... -> (x - 3z + 2) * (...)
//   subterms     the normal form of every sum inside the subterm itself, since a factor is often already written
//                somewhere in the expression
// Repeated factors come out one per step; the quotient is proposed expanded and may be factored again.
template<typename IFindPolynomial, typename IScreenDivision, typename IFindQuotient, typename IFindLinearFactors,
         typename IRender, typename IMeasureRenderCost, typename IMakeFunctor, typename IMeasureCost>
struct poly_factor_detector {
    poly_factor_detector(IFindPolynomial& find_polynomial,
                         IScreenDivision& screen_division,
                         IFindQuotient& find_quotient,
                         IFindLinearFactors& find_linear_factors,
                         IRender& render,
                         IMeasureRenderCost& measure_render_cost,
                         IMakeFunctor& make_functor,
                         IMeasureCost& measure_cost,
                         poly_symbols symbols,
                         size_t max_factor_candidates = k_poly_default_max_factor_candidates,
                         size_t max_constant_divisors = k_poly_default_max_constant_divisors,
                         uint64_t max_constant_divisor = k_poly_default_max_constant_divisor);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    void collect_subterm_candidates(const expr* e, std::set<poly_polynomial>& candidates);
    static poly_polynomial make_linear(uint32_t first_variable, const integer& first_coefficient,
                                       uint32_t second_variable, const integer& second_coefficient,
                                       const integer& constant);

    static constexpr int k_root_slopes[] = {1, 2, 3};
    static constexpr int k_root_offsets[] = {1, 2, 3};
    static constexpr int k_pair_slopes[] = {1, 2};
    static constexpr int k_pair_partner_slopes[] = {1, 2, -1, -2};
    static constexpr size_t k_product_nodes = 1;    // the `mul` joining divisor and quotient

    IFindPolynomial& find_polynomial_;
    IScreenDivision& screen_division_;
    IFindQuotient& find_quotient_;
    IFindLinearFactors& find_linear_factors_;
    IRender& render_;
    IMeasureRenderCost& measure_render_cost_;
    IMakeFunctor& make_functor_;
    IMeasureCost& measure_cost_;
    poly_symbols symbols_;
    size_t max_factor_candidates_;
    size_t max_constant_divisors_;
    uint64_t max_constant_divisor_;
};

#define POLY_FACTOR_DETECTOR_TEMPLATE                                                                         \
    template<typename IFindPolynomial, typename IScreenDivision, typename IFindQuotient, typename IFindLinearFactors, \
             typename IRender, typename IMeasureRenderCost, typename IMakeFunctor, typename IMeasureCost>
#define POLY_FACTOR_DETECTOR                                                                                \
    poly_factor_detector<IFindPolynomial, IScreenDivision, IFindQuotient, IFindLinearFactors, IRender,     \
                         IMeasureRenderCost, IMakeFunctor, IMeasureCost>

POLY_FACTOR_DETECTOR_TEMPLATE POLY_FACTOR_DETECTOR::poly_factor_detector(
    IFindPolynomial& find_polynomial,
    IScreenDivision& screen_division,
    IFindQuotient& find_quotient,
    IFindLinearFactors& find_linear_factors,
    IRender& render,
    IMeasureRenderCost& measure_render_cost,
    IMakeFunctor& make_functor,
    IMeasureCost& measure_cost,
    poly_symbols symbols,
    size_t max_factor_candidates,
    size_t max_constant_divisors,
    uint64_t max_constant_divisor)
    : find_polynomial_(find_polynomial)
    , screen_division_(screen_division)
    , find_quotient_(find_quotient)
    , find_linear_factors_(find_linear_factors)
    , render_(render)
    , measure_render_cost_(measure_render_cost)
    , make_functor_(make_functor)
    , measure_cost_(measure_cost)
    , symbols_(symbols)
    , max_factor_candidates_(max_factor_candidates)
    , max_constant_divisors_(max_constant_divisors)
    , max_constant_divisor_(max_constant_divisor) {}

POLY_FACTOR_DETECTOR_TEMPLATE void POLY_FACTOR_DETECTOR::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return;
    const std::optional<poly_polynomial> found = find_polynomial_.find_polynomial(e);
    if (!found.has_value() || found.value().terms.size() < 2)
        return;
    const poly_polynomial& polynomial = found.value();
    std::set<poly_polynomial> candidates;

    // content
    integer common_factor = 0;
    std::map<uint32_t, uint32_t> shared;
    std::map<uint32_t, size_t> occurrences;
    for (const auto& [monomial, coefficient] : polynomial.terms) {
        common_factor = boost::multiprecision::gcd(common_factor, coefficient);
        for (const poly_power& power : monomial.powers) {
            const bool first = !shared.contains(power.variable);
            shared[power.variable] = first ? power.exponent : std::min(shared[power.variable], power.exponent);
            ++occurrences[power.variable];
        }
    }
    poly_monomial common;
    for (const auto& [variable, exponent] : shared) {
        const bool in_every_term = occurrences[variable] == polynomial.terms.size();
        if (in_every_term)
            common.powers.push_back(poly_power{.variable = variable, .exponent = exponent});
    }
    const integer sign = polynomial.terms.rbegin()->second < 0 ? integer(-1) : integer(1);
    const integer scale = common_factor * sign;
    const bool nontrivial = scale != 1 || !common.powers.empty();
    if (nontrivial) {
        poly_polynomial content;
        content.terms.emplace(common, scale);
        candidates.insert(content);
    }

    // roots and pairs
    std::set<integer> offsets(std::begin(k_root_offsets), std::end(k_root_offsets));
    const auto constant = polynomial.terms.find(poly_monomial{});
    const integer constant_term =
        constant == polynomial.terms.end() ? integer(0) : integer(boost::multiprecision::abs(constant->second));
    for (integer divisor = 1;
         divisor <= constant_term && divisor <= max_constant_divisor_ && offsets.size() < max_constant_divisors_;
         ++divisor) {
        const bool divides = constant_term % divisor == 0;
        if (divides)
            offsets.insert(divisor);
    }
    std::set<uint32_t> variables;
    for (const auto& [monomial, coefficient] : polynomial.terms)
        for (const poly_power& power : monomial.powers)
            variables.insert(power.variable);
    for (const uint32_t variable : variables) {
        for (const int slope : k_root_slopes)
            for (const integer& offset : offsets) {
                candidates.insert(make_linear(variable, integer(slope), variable, integer(0), offset));
                candidates.insert(make_linear(variable, integer(slope), variable, integer(0), integer(-offset)));
            }
        for (const uint32_t partner : variables) {
            if (partner <= variable)
                continue;
            for (const int slope : k_pair_slopes)
                for (const int partner_slope : k_pair_partner_slopes)
                    candidates.insert(
                        make_linear(variable, integer(slope), partner, integer(partner_slope), integer(0)));
        }
    }

    // restriction
    for (const poly_polynomial& linear : find_linear_factors_.find_linear_factors(polynomial))
        candidates.insert(linear);

    // subterms
    collect_subterm_candidates(e, candidates);
    candidates.erase(polynomial);

    const size_t cost = measure_cost_.measure_cost(e);
    size_t examined = 0;
    for (const poly_polynomial& candidate : candidates) {
        if (examined == max_factor_candidates_)
            return;
        ++examined;
        if (!screen_division_.screen(polynomial, candidate))
            continue;
        const std::optional<poly_polynomial> quotient = find_quotient_.find_quotient(polynomial, candidate);
        if (!quotient.has_value())
            continue;
        const bool trivial = quotient.value().terms.size() == 1
            && quotient.value().terms.begin()->first.powers.empty()
            && boost::multiprecision::abs(quotient.value().terms.begin()->second) == 1;
        if (trivial)
            continue;
        const size_t factored_cost = k_product_nodes + measure_render_cost_.measure_cost(candidate)
                                   + measure_render_cost_.measure_cost(quotient.value());
        if (factored_cost > cost)
            continue;
        out.push_back([this, candidate, quotient = quotient.value()]() {
            return make_functor_.make_functor(symbols_.mul, {render_.render(candidate), render_.render(quotient)});
        });
    }
}

POLY_FACTOR_DETECTOR_TEMPLATE void POLY_FACTOR_DETECTOR::collect_subterm_candidates(
    const expr* e, std::set<poly_polynomial>& candidates) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return;
    const std::optional<poly_polynomial> polynomial = find_polynomial_.find_polynomial(e);
    if (polynomial.has_value() && polynomial.value().terms.size() >= 2)
        candidates.insert(polynomial.value());
    for (const expr* arg : functor->args)
        collect_subterm_candidates(arg, candidates);
}

// a*v + b*w + constant; pass b = 0 for a single variable.
POLY_FACTOR_DETECTOR_TEMPLATE poly_polynomial POLY_FACTOR_DETECTOR::make_linear(
    uint32_t first_variable, const integer& first_coefficient, uint32_t second_variable,
    const integer& second_coefficient, const integer& constant) {
    poly_polynomial linear;
    linear.terms.emplace(poly_monomial{.powers = {poly_power{.variable = first_variable, .exponent = 1}}},
                         first_coefficient);
    if (second_coefficient != 0)
        linear.terms.emplace(poly_monomial{.powers = {poly_power{.variable = second_variable, .exponent = 1}}},
                             second_coefficient);
    if (constant != 0)
        linear.terms.emplace(poly_monomial{}, constant);
    return linear;
}

#undef POLY_FACTOR_DETECTOR
#undef POLY_FACTOR_DETECTOR_TEMPLATE

#endif
