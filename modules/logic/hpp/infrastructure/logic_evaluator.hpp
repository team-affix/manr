#ifndef LOGIC_EVALUATOR_HPP
#define LOGIC_EVALUATOR_HPP

#include <optional>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// The truth value of a formula at an input `point(v1, ..., vk)` of 0s and 1s, as the literal 0 or 1: 1 where the
// formula holds as a condition (`IEvaluateConditionAt`), 0 where it fails. No value where the condition has no answer.
template<typename IEvaluateConditionAt, typename IMakeLiteral>
struct logic_evaluator {
    logic_evaluator(IEvaluateConditionAt& evaluate_condition_at, IMakeLiteral& make_literal);
    std::optional<const expr*> evaluate_at(const expr* e, const expr* input);
private:
    IEvaluateConditionAt& evaluate_condition_at_;
    IMakeLiteral& make_literal_;
};

#define LOGIC_EVALUATOR_TEMPLATE template<typename IEvaluateConditionAt, typename IMakeLiteral>
#define LOGIC_EVALUATOR          logic_evaluator<IEvaluateConditionAt, IMakeLiteral>

LOGIC_EVALUATOR_TEMPLATE LOGIC_EVALUATOR::logic_evaluator(IEvaluateConditionAt& evaluate_condition_at,
                                                          IMakeLiteral& make_literal)
    : evaluate_condition_at_(evaluate_condition_at)
    , make_literal_(make_literal) {}

LOGIC_EVALUATOR_TEMPLATE std::optional<const expr*> LOGIC_EVALUATOR::evaluate_at(const expr* e, const expr* input) {
    const std::optional<bool> truth = evaluate_condition_at_.evaluate_condition_at(e, input);
    if (!truth.has_value())
        return std::nullopt;
    return make_literal_.make_literal(integer(truth.value() ? 1 : 0));
}

#undef LOGIC_EVALUATOR
#undef LOGIC_EVALUATOR_TEMPLATE

#endif
