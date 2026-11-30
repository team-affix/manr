#ifndef POLY_HORNER_DETECTOR_HPP
#define POLY_HORNER_DETECTOR_HPP

#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/poly_polynomial.hpp"
#include "value_objects/rewrite.hpp"

// Detector: the Horner form of a subterm, when that is smaller. Detection renders it to decide, since rendering is
// linear in the terms; the rewrite is ready-made. Dense polynomials in one variable shrink
// from about 4 nodes per term to about 4 nodes per degree with no powers.
template<typename IFindPolynomial, typename IRenderHorner, typename IMeasureCost>
struct poly_horner_detector {
    poly_horner_detector(IFindPolynomial& find_polynomial, IRenderHorner& render_horner, IMeasureCost& measure_cost);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    IFindPolynomial& find_polynomial_;
    IRenderHorner& render_horner_;
    IMeasureCost& measure_cost_;
};

#define POLY_HORNER_DETECTOR_TEMPLATE template<typename IFindPolynomial, typename IRenderHorner, typename IMeasureCost>
#define POLY_HORNER_DETECTOR          poly_horner_detector<IFindPolynomial, IRenderHorner, IMeasureCost>

POLY_HORNER_DETECTOR_TEMPLATE POLY_HORNER_DETECTOR::poly_horner_detector(
    IFindPolynomial& find_polynomial, IRenderHorner& render_horner, IMeasureCost& measure_cost)
    : find_polynomial_(find_polynomial)
    , render_horner_(render_horner)
    , measure_cost_(measure_cost) {}

POLY_HORNER_DETECTOR_TEMPLATE void POLY_HORNER_DETECTOR::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return;
    const std::optional<poly_polynomial> polynomial = find_polynomial_.find_polynomial(e);
    if (!polynomial.has_value() || polynomial.value().terms.size() < 2)
        return;
    const expr* horner = render_horner_.render(polynomial.value());
    if (measure_cost_.measure_cost(horner) >= measure_cost_.measure_cost(e))
        return;
    out.push_back([horner]() { return horner; });
}

#undef POLY_HORNER_DETECTOR
#undef POLY_HORNER_DETECTOR_TEMPLATE

#endif
