#ifndef PROG_EVALUATOR_HPP
#define PROG_EVALUATOR_HPP

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"

// The value of a program model at an input: a data model is its own value; a function model is applied to the input,
// spread over its parameters when the input is a tuple `point(a1, ..., ak)` of as many (the first `#(k-1)`, the last
// `#0`), else taken whole by a function of one parameter (a one-element tuple is always spread).
template<typename IInterpret>
struct prog_evaluator {
    prog_evaluator(IInterpret& interpret, uint32_t point_symbol);
    std::optional<const expr*> evaluate_at(const expr* model, const expr* input);
private:
    IInterpret& interpret_;
    uint32_t point_symbol_;
};

#define PROG_EVALUATOR_TEMPLATE template<typename IInterpret>
#define PROG_EVALUATOR          prog_evaluator<IInterpret>

PROG_EVALUATOR_TEMPLATE PROG_EVALUATOR::prog_evaluator(IInterpret& interpret, uint32_t point_symbol)
    : interpret_(interpret)
    , point_symbol_(point_symbol) {}

PROG_EVALUATOR_TEMPLATE std::optional<const expr*> PROG_EVALUATOR::evaluate_at(const expr* model,
                                                                               const expr* input) {
    const expr::functor* tuple = std::get_if<expr::functor>(&input->content);
    const bool spreads = tuple != nullptr && tuple->id == point_symbol_;
    if (!spreads)
        return interpret_.interpret(model, {}, {input});
    const std::optional<const expr*> spread = interpret_.interpret(model, {}, tuple->args);
    const bool single = tuple->args.size() == 1;
    if (spread.has_value() || single)
        return spread;
    return interpret_.interpret(model, {}, {input});
}

#undef PROG_EVALUATOR
#undef PROG_EVALUATOR_TEMPLATE

#endif
