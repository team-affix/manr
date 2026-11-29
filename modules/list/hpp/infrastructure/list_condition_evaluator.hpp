#ifndef LIST_CONDITION_EVALUATOR_HPP
#define LIST_CONDITION_EVALUATOR_HPP

#include <cstdint>
#include <optional>
#include <variant>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// Whether a condition over lists holds at a list it is applied to: `lt(a, b)` holds where the values of `a` and `b`
// (through the list evaluator) are literals and the first is less, for regions over lists. No answer for anything
// else, or where either value is not a literal.
template<typename IEvaluateAt, typename IFindLiteralValue>
struct list_condition_evaluator {
    list_condition_evaluator(IEvaluateAt& evaluate_at, IFindLiteralValue& find_literal_value, uint32_t less_symbol);
    std::optional<bool> evaluate_condition_at(const expr* condition, const expr* input);
private:
    IEvaluateAt& evaluate_at_;
    IFindLiteralValue& find_literal_value_;
    uint32_t less_symbol_;
};

#define LIST_CONDITION_EVALUATOR_TEMPLATE template<typename IEvaluateAt, typename IFindLiteralValue>
#define LIST_CONDITION_EVALUATOR          list_condition_evaluator<IEvaluateAt, IFindLiteralValue>

LIST_CONDITION_EVALUATOR_TEMPLATE LIST_CONDITION_EVALUATOR::list_condition_evaluator(
    IEvaluateAt& evaluate_at, IFindLiteralValue& find_literal_value, uint32_t less_symbol)
    : evaluate_at_(evaluate_at)
    , find_literal_value_(find_literal_value)
    , less_symbol_(less_symbol) {}

LIST_CONDITION_EVALUATOR_TEMPLATE std::optional<bool> LIST_CONDITION_EVALUATOR::evaluate_condition_at(
    const expr* condition, const expr* input) {
    const expr::functor* functor = std::get_if<expr::functor>(&condition->content);
    const bool comparison = functor != nullptr && functor->id == less_symbol_ && functor->args.size() == 2;
    if (!comparison)
        return std::nullopt;
    const std::optional<const expr*> left = evaluate_at_.evaluate_at(functor->args[0], input);
    if (!left.has_value())
        return std::nullopt;
    const std::optional<const expr*> right = evaluate_at_.evaluate_at(functor->args[1], input);
    if (!right.has_value())
        return std::nullopt;
    const std::optional<integer> left_value = find_literal_value_.find_value(left.value());
    const std::optional<integer> right_value = find_literal_value_.find_value(right.value());
    if (!left_value.has_value() || !right_value.has_value())
        return std::nullopt;
    return left_value.value() < right_value.value();
}

#undef LIST_CONDITION_EVALUATOR
#undef LIST_CONDITION_EVALUATOR_TEMPLATE

#endif
