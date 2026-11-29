#ifndef LOGIC_LEAF_CONDITION_EVALUATOR_HPP
#define LOGIC_LEAF_CONDITION_EVALUATOR_HPP

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// Whether a leaf of a formula holds at an input `point(v1, ..., vk)` of 0s and 1s: the i-th variable is the i-th
// coordinate, and a constant is itself; it holds where it is 1. No answer for anything but a nullary functor, a value
// other than 0 or 1, or an input that is not a point of one coordinate per variable.
template<typename IFindLiteralValue>
struct logic_leaf_condition_evaluator {
    logic_leaf_condition_evaluator(IFindLiteralValue& find_literal_value, std::vector<uint32_t> variables);
    std::optional<bool> evaluate_condition_at(const expr* condition, const expr* input);
private:
    IFindLiteralValue& find_literal_value_;
    std::vector<uint32_t> variables_;
};

#define LOGIC_LEAF_CONDITION_EVALUATOR_TEMPLATE template<typename IFindLiteralValue>
#define LOGIC_LEAF_CONDITION_EVALUATOR          logic_leaf_condition_evaluator<IFindLiteralValue>

LOGIC_LEAF_CONDITION_EVALUATOR_TEMPLATE LOGIC_LEAF_CONDITION_EVALUATOR::logic_leaf_condition_evaluator(
    IFindLiteralValue& find_literal_value, std::vector<uint32_t> variables)
    : find_literal_value_(find_literal_value)
    , variables_(std::move(variables)) {}

LOGIC_LEAF_CONDITION_EVALUATOR_TEMPLATE std::optional<bool> LOGIC_LEAF_CONDITION_EVALUATOR::evaluate_condition_at(
    const expr* condition, const expr* input) {
    const expr::functor* point = std::get_if<expr::functor>(&input->content);
    if (point == nullptr || point->args.size() != variables_.size())
        return std::nullopt;
    const expr::functor* leaf = std::get_if<expr::functor>(&condition->content);
    if (leaf == nullptr || !leaf->args.empty())
        return std::nullopt;
    const auto variable = std::find(variables_.begin(), variables_.end(), leaf->id);
    const expr* constant = variable == variables_.end() ? condition : point->args[variable - variables_.begin()];
    const std::optional<integer> value = find_literal_value_.find_value(constant);
    const bool truth_value = value.has_value() && (value.value() == 0 || value.value() == 1);
    if (!truth_value)
        return std::nullopt;
    return value.value() == 1;
}

#undef LOGIC_LEAF_CONDITION_EVALUATOR
#undef LOGIC_LEAF_CONDITION_EVALUATOR_TEMPLATE

#endif
