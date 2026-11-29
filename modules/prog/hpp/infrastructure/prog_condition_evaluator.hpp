#ifndef PROG_CONDITION_EVALUATOR_HPP
#define PROG_CONDITION_EVALUATOR_HPP

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// Whether a condition, an open program body, holds at an input: its indices read the input (the arguments of a tuple
// `point(a1, ..., ak)`, the first `#(k-1)` and the last `#0`, or the input itself as `#0`), and it holds where its
// value is a nonzero literal. No answer where it has no literal value.
template<typename IInterpret, typename IFindLiteralValue>
struct prog_condition_evaluator {
    prog_condition_evaluator(IInterpret& interpret, IFindLiteralValue& find_literal_value, uint32_t point_symbol);
    std::optional<bool> evaluate_condition_at(const expr* condition, const expr* input);
private:
    IInterpret& interpret_;
    IFindLiteralValue& find_literal_value_;
    uint32_t point_symbol_;
};

#define PROG_CONDITION_EVALUATOR_TEMPLATE template<typename IInterpret, typename IFindLiteralValue>
#define PROG_CONDITION_EVALUATOR          prog_condition_evaluator<IInterpret, IFindLiteralValue>

PROG_CONDITION_EVALUATOR_TEMPLATE PROG_CONDITION_EVALUATOR::prog_condition_evaluator(
    IInterpret& interpret, IFindLiteralValue& find_literal_value, uint32_t point_symbol)
    : interpret_(interpret)
    , find_literal_value_(find_literal_value)
    , point_symbol_(point_symbol) {}

PROG_CONDITION_EVALUATOR_TEMPLATE std::optional<bool> PROG_CONDITION_EVALUATOR::evaluate_condition_at(
    const expr* condition, const expr* input) {
    const expr::functor* tuple = std::get_if<expr::functor>(&input->content);
    const bool spreads = tuple != nullptr && tuple->id == point_symbol_;
    const std::optional<const expr*> truth =
        interpret_.interpret(condition, spreads ? tuple->args : std::vector<const expr*>{input}, {});
    const std::optional<integer> value =
        truth.has_value() ? find_literal_value_.find_value(truth.value()) : std::optional<integer>{};
    if (!value.has_value())
        return std::nullopt;
    return value.value() != 0;
}

#undef PROG_CONDITION_EVALUATOR
#undef PROG_CONDITION_EVALUATOR_TEMPLATE

#endif
