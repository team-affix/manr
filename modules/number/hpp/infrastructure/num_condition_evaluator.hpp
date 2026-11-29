#ifndef NUM_CONDITION_EVALUATOR_HPP
#define NUM_CONDITION_EVALUATOR_HPP

#include <optional>
#include <variant>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/num_symbols.hpp"

// Whether a condition holds at an input with the number-theory primitives on top of another domain: `is_prime(a)`
// holds where the value of `a` (through the number evaluator, so primitives nest inside it) is prime. Every other
// condition goes to the inner domain. No answer past the sieve's range.
template<typename IEvaluateInnerConditionAt,
         typename IEvaluateAt,
         typename IFindLiteralValue,
         typename IFindPrimality>
struct num_condition_evaluator {
    num_condition_evaluator(IEvaluateInnerConditionAt& evaluate_inner_condition_at,
                            IEvaluateAt& evaluate_at,
                            IFindLiteralValue& find_literal_value,
                            IFindPrimality& find_primality,
                            num_symbols symbols);
    std::optional<bool> evaluate_condition_at(const expr* condition, const expr* input);
private:
    IEvaluateInnerConditionAt& evaluate_inner_condition_at_;
    IEvaluateAt& evaluate_at_;
    IFindLiteralValue& find_literal_value_;
    IFindPrimality& find_primality_;
    num_symbols symbols_;
};

#define NUM_CONDITION_EVALUATOR_TEMPLATE                                                                    \
    template<typename IEvaluateInnerConditionAt, typename IEvaluateAt, typename IFindLiteralValue, \
             typename IFindPrimality>
#define NUM_CONDITION_EVALUATOR \
    num_condition_evaluator<IEvaluateInnerConditionAt, IEvaluateAt, IFindLiteralValue, IFindPrimality>

NUM_CONDITION_EVALUATOR_TEMPLATE NUM_CONDITION_EVALUATOR::num_condition_evaluator(
    IEvaluateInnerConditionAt& evaluate_inner_condition_at,
    IEvaluateAt& evaluate_at,
    IFindLiteralValue& find_literal_value,
    IFindPrimality& find_primality,
    num_symbols symbols)
    : evaluate_inner_condition_at_(evaluate_inner_condition_at)
    , evaluate_at_(evaluate_at)
    , find_literal_value_(find_literal_value)
    , find_primality_(find_primality)
    , symbols_(symbols) {}

NUM_CONDITION_EVALUATOR_TEMPLATE std::optional<bool> NUM_CONDITION_EVALUATOR::evaluate_condition_at(const expr* condition,
                                                                                                    const expr* input) {
    const expr::functor* functor = std::get_if<expr::functor>(&condition->content);
    const bool primitive = functor != nullptr && functor->args.size() == 1 && functor->id == symbols_.is_prime;
    if (!primitive)
        return evaluate_inner_condition_at_.evaluate_condition_at(condition, input);
    const std::optional<const expr*> value = evaluate_at_.evaluate_at(functor->args[0], input);
    if (!value.has_value())
        return std::nullopt;
    const std::optional<integer> argument = find_literal_value_.find_value(value.value());
    if (!argument.has_value())
        return std::nullopt;
    return find_primality_.find_primality(argument.value());
}

#undef NUM_CONDITION_EVALUATOR
#undef NUM_CONDITION_EVALUATOR_TEMPLATE

#endif
