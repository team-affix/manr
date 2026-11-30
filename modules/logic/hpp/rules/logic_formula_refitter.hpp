#ifndef LOGIC_FORMULA_REFITTER_HPP
#define LOGIC_FORMULA_REFITTER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/logic_symbols.hpp"
#include "value_objects/pw_data_point.hpp"
#include "value_objects/rewrite.hpp"

constexpr size_t k_logic_default_max_refit_holes = 4;
constexpr size_t k_logic_default_max_refit_width = 8;

// Local rule: reduces a Boolean formula by its meaning. A subformula over the inputs (connectives, primitives, 0, 1
// and the input indices) is evaluated on every input row, and its truth table is fitted again by the logic detectors
// (primitives, compositions, parities, covers); the smallest fit that reproduces the table and is smaller than the
// subformula is proposed. Applied at every position, it recovers primitives and their compositions bottom-up
// (`or(and(#1, not(#0)), and(not(#1), #0))` becomes `xor(#1, #0)`).
//
// Free variables are holes it may bind: with holes in the subformula, a row where some choice of the holes' values
// gives 1 and another gives 0 is a don't care, since a binding of the holes to a function of the inputs can give
// either there. So `or(and(not(#1), #0), ?0)` becomes `xor(#1, #0)`, with `?0` bound to the missing half. Rows the
// holes cannot change are kept. This assumes the holes occur nowhere outside the subformula, as the extension binder
// does. The table has a row per input assignment, so this is a bounded rule, one among the structural ones: nothing
// over more than `max_refit_width` inputs (2^width rows) or `max_refit_holes` holes, for a subformula smaller than 3,
// or for anything outside the vocabulary.
template<typename IMeasureCost,
         typename IEvaluateConditionAt,
         typename IProposeHypotheses,
         typename IFindLiteralValue,
         typename ICollectHoles,
         typename IMakeLiteral,
         typename IMakePoint,
         typename IMakeFunctor>
struct logic_formula_refitter {
    logic_formula_refitter(IMeasureCost& measure_cost,
                           IEvaluateConditionAt& evaluate_condition_at,
                           IProposeHypotheses& propose_hypotheses,
                           IFindLiteralValue& find_literal_value,
                           ICollectHoles& collect_holes,
                           IMakeLiteral& make_literal,
                           IMakePoint& make_point,
                           IMakeFunctor& make_functor,
                           logic_symbols symbols,
                           std::vector<uint32_t> variables,
                           size_t max_refit_width = k_logic_default_max_refit_width,
                           size_t max_refit_holes = k_logic_default_max_refit_holes);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    // the smallest subformula refitted
    static constexpr size_t k_min_cost = 3;

    const expr* find_refit(const expr* e);
    bool is_formula(const expr* e) const;
    const expr* substitute(const expr* e, const std::vector<uint32_t>& holes, uint64_t assignment);
    std::optional<bool> find_constant(const std::vector<pw_data_point>& points);

    IMeasureCost& measure_cost_;
    IEvaluateConditionAt& evaluate_condition_at_;
    IProposeHypotheses& propose_hypotheses_;
    IFindLiteralValue& find_literal_value_;
    ICollectHoles& collect_holes_;
    IMakeLiteral& make_literal_;
    IMakePoint& make_point_;
    IMakeFunctor& make_functor_;
    logic_symbols symbols_;
    std::vector<uint32_t> variables_;
    size_t max_refit_width_;
    size_t max_refit_holes_;
    std::unordered_map<const expr*, const expr*> refits_;
};

#define LOGIC_FORMULA_REFITTER_TEMPLATE                                                                 \
    template<typename IMeasureCost, typename IEvaluateConditionAt, typename IProposeHypotheses, typename IFindLiteralValue, \
             typename ICollectHoles, typename IMakeLiteral, typename IMakePoint, typename IMakeFunctor>
#define LOGIC_FORMULA_REFITTER                                                                              \
    logic_formula_refitter<IMeasureCost, IEvaluateConditionAt, IProposeHypotheses, IFindLiteralValue, ICollectHoles, \
                           IMakeLiteral, IMakePoint, IMakeFunctor>

LOGIC_FORMULA_REFITTER_TEMPLATE LOGIC_FORMULA_REFITTER::logic_formula_refitter(IMeasureCost& measure_cost,
                                                                               IEvaluateConditionAt& evaluate_condition_at,
                                                                               IProposeHypotheses& propose_hypotheses,
                                                                               IFindLiteralValue& find_literal_value,
                                                                               ICollectHoles& collect_holes,
                                                                               IMakeLiteral& make_literal,
                                                                               IMakePoint& make_point,
                                                                               IMakeFunctor& make_functor,
                                                                               logic_symbols symbols,
                                                                               std::vector<uint32_t> variables,
                                                                               size_t max_refit_width,
                                                                               size_t max_refit_holes)
    : measure_cost_(measure_cost)
    , evaluate_condition_at_(evaluate_condition_at)
    , propose_hypotheses_(propose_hypotheses)
    , find_literal_value_(find_literal_value)
    , collect_holes_(collect_holes)
    , make_literal_(make_literal)
    , make_point_(make_point)
    , make_functor_(make_functor)
    , symbols_(symbols)
    , variables_(std::move(variables))
    , max_refit_width_(max_refit_width)
    , max_refit_holes_(max_refit_holes)
    , refits_() {}

LOGIC_FORMULA_REFITTER_TEMPLATE void LOGIC_FORMULA_REFITTER::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return;
    const bool too_wide = variables_.size() > max_refit_width_;
    if (too_wide)
        return;
    if (measure_cost_.measure_cost(e) < k_min_cost)
        return;
    const auto known = refits_.find(e);
    const expr* refit = known != refits_.end() ? known->second : find_refit(e);
    if (known == refits_.end())
        refits_.emplace(e, refit);
    if (refit == nullptr)
        return;
    out.push_back([refit]() { return refit; });
}

// The smallest fit of e's truth table, or nullptr when there is none smaller than e.
LOGIC_FORMULA_REFITTER_TEMPLATE const expr* LOGIC_FORMULA_REFITTER::find_refit(const expr* e) {
    if (!is_formula(e))
        return nullptr;
    std::set<uint32_t> hole_set;
    collect_holes_.collect_holes(e, hole_set);
    if (hole_set.size() > max_refit_holes_)
        return nullptr;
    const std::vector<uint32_t> holes(hole_set.begin(), hole_set.end());
    std::vector<const expr*> filled;
    for (uint64_t assignment = 0; assignment < (uint64_t(1) << holes.size()); ++assignment)
        filled.push_back(substitute(e, holes, assignment));
    // the rows the holes cannot change, as data points
    std::vector<pw_data_point> points;
    for (uint64_t row = 0; row < (uint64_t(1) << variables_.size()); ++row) {
        const expr* input = make_point_.make_point(row, variables_.size());
        bool seen_true = false;
        bool seen_false = false;
        for (const expr* formula : filled) {
            const std::optional<bool> truth = evaluate_condition_at_.evaluate_condition_at(formula, input);
            if (!truth.has_value())
                return nullptr;
            seen_true = seen_true || truth.value();
            seen_false = seen_false || !truth.value();
        }
        if (seen_true && seen_false)
            continue;
        const expr* output = make_literal_.make_literal(integer(seen_true ? 1 : 0));
        points.push_back(pw_data_point{.input = input, .output = output});
    }
    const size_t limit = measure_cost_.measure_cost(e);
    const std::optional<bool> constant = find_constant(points);
    if (constant.has_value())
        return make_literal_.make_literal(integer(constant.value() ? 1 : 0));
    std::vector<const expr*> candidates;
    propose_hypotheses_.propose_hypotheses(points, candidates);
    const expr* best = nullptr;
    size_t best_cost = limit;
    for (const expr* candidate : candidates) {
        const size_t cost = measure_cost_.measure_cost(candidate);
        if (cost >= best_cost)
            continue;
        bool exact = true;
        for (const pw_data_point& point : points) {
            const std::optional<bool> truth = evaluate_condition_at_.evaluate_condition_at(candidate, point.input);
            const integer expected = find_literal_value_.find_value(point.output).value();
            exact = exact && truth.has_value() && (truth.value() ? 1 : 0) == expected;
            if (!exact)
                break;
        }
        if (!exact)
            continue;
        best = candidate;
        best_cost = cost;
    }
    return best;
}

// Whether e is in the vocabulary: connectives, primitives, nullary functors and holes.
LOGIC_FORMULA_REFITTER_TEMPLATE bool LOGIC_FORMULA_REFITTER::is_formula(const expr* e) const {
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr)
        return true;
    const expr::functor& functor = std::get<expr::functor>(e->content);
    if (functor.args.empty())
        return true;
    const uint32_t id = functor.id;
    const bool connective = id == symbols_.conjunction || id == symbols_.disjunction || id == symbols_.exclusion
                            || id == symbols_.negation || id == symbols_.equivalence
                            || id == symbols_.alternative_denial || id == symbols_.joint_denial
                            || id == symbols_.implication || id == symbols_.majority || id == symbols_.multiplexer;
    if (!connective)
        return false;
    for (const expr* arg : functor.args)
        if (!is_formula(arg))
            return false;
    return true;
}

// e with the i-th hole replaced by bit i of `assignment`.
LOGIC_FORMULA_REFITTER_TEMPLATE const expr* LOGIC_FORMULA_REFITTER::substitute(
    const expr* e, const std::vector<uint32_t>& holes, uint64_t assignment) {
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr) {
        const size_t index = std::find(holes.begin(), holes.end(), hole->index) - holes.begin();
        return make_literal_.make_literal(integer((assignment >> index) & 1));
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    if (functor.args.empty())
        return e;
    std::vector<const expr*> args;
    args.reserve(functor.args.size());
    for (const expr* arg : functor.args)
        args.push_back(substitute(arg, holes, assignment));
    return make_functor_.make_functor(functor.id, args);
}

// The one output every point has, if they all agree (none counts as 0: the holes can give anything).
LOGIC_FORMULA_REFITTER_TEMPLATE std::optional<bool> LOGIC_FORMULA_REFITTER::find_constant(
    const std::vector<pw_data_point>& points) {
    if (points.empty())
        return false;
    for (const pw_data_point& point : points)
        if (point.output != points.front().output)
            return std::nullopt;
    return find_literal_value_.find_value(points.front().output).value() == 1;
}

#undef LOGIC_FORMULA_REFITTER
#undef LOGIC_FORMULA_REFITTER_TEMPLATE

#endif
