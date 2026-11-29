#ifndef LOGIC_CONDITION_EVALUATOR_HPP
#define LOGIC_CONDITION_EVALUATOR_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/logic_symbols.hpp"

// Decides a condition built with the logic connectives over another domain's conditions: `and`, `or`, `xor`, `xnor`,
// `nand`, `nor`, `imp`, `not`, `maj` and `mux` combine what their operands decide (`IEvaluateConnective`; `mux`
// decides only the branch its selector picks), and every other condition (`lt(0, #0)`, `is_prime(#0)`, a residue, or
// a formula's leaf) goes to the inner domain. So a filter or a region can take any Boolean function of the inner
// domain's predicates. No answer when an operand has none.
template<typename IEvaluateInnerConditionAt, typename IEvaluateConnective>
struct logic_condition_evaluator {
    logic_condition_evaluator(IEvaluateInnerConditionAt& evaluate_inner_condition_at,
                              IEvaluateConnective& evaluate_connective,
                              logic_symbols symbols);
    std::optional<bool> evaluate_condition_at(const expr* condition, const expr* input);
private:
    IEvaluateInnerConditionAt& evaluate_inner_condition_at_;
    IEvaluateConnective& evaluate_connective_;
    logic_symbols symbols_;
};

#define LOGIC_CONDITION_EVALUATOR_TEMPLATE template<typename IEvaluateInnerConditionAt, typename IEvaluateConnective>
#define LOGIC_CONDITION_EVALUATOR          logic_condition_evaluator<IEvaluateInnerConditionAt, IEvaluateConnective>

LOGIC_CONDITION_EVALUATOR_TEMPLATE LOGIC_CONDITION_EVALUATOR::logic_condition_evaluator(
    IEvaluateInnerConditionAt& evaluate_inner_condition_at,
    IEvaluateConnective& evaluate_connective,
    logic_symbols symbols)
    : evaluate_inner_condition_at_(evaluate_inner_condition_at)
    , evaluate_connective_(evaluate_connective)
    , symbols_(symbols) {}

LOGIC_CONDITION_EVALUATOR_TEMPLATE std::optional<bool> LOGIC_CONDITION_EVALUATOR::evaluate_condition_at(
    const expr* condition, const expr* input) {
    const expr::functor* functor = std::get_if<expr::functor>(&condition->content);
    if (functor == nullptr)
        return std::nullopt;
    const size_t arity = functor->args.size();
    if (functor->id == symbols_.multiplexer && arity == 3) {
        const std::optional<bool> select = evaluate_condition_at(functor->args[0], input);
        if (!select.has_value())
            return std::nullopt;
        return evaluate_condition_at(functor->args[select.value() ? 1 : 2], input);
    }
    const bool binary = functor->id == symbols_.conjunction || functor->id == symbols_.disjunction
                        || functor->id == symbols_.exclusion || functor->id == symbols_.equivalence
                        || functor->id == symbols_.alternative_denial || functor->id == symbols_.joint_denial
                        || functor->id == symbols_.implication;
    const bool connective = (functor->id == symbols_.negation && arity == 1)
                            || (functor->id == symbols_.majority && arity == 3) || (binary && arity == 2);
    if (!connective)
        return evaluate_inner_condition_at_.evaluate_condition_at(condition, input);
    std::vector<bool> operands;
    operands.reserve(arity);
    for (const expr* arg : functor->args) {
        const std::optional<bool> operand = evaluate_condition_at(arg, input);
        if (!operand.has_value())
            return std::nullopt;
        operands.push_back(operand.value());
    }
    return evaluate_connective_.evaluate_connective(functor->id, operands);
}

#undef LOGIC_CONDITION_EVALUATOR
#undef LOGIC_CONDITION_EVALUATOR_TEMPLATE

#endif
