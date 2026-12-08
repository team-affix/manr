#ifndef TREE_FOLD_CALLABLE_HPP
#define TREE_FOLD_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer_tree.hpp"

// The callable of `fold` over a tree: structural recursion. The empty tree gives the base; a node gives
// step(value, fold(left), fold(right)). The step's result may be of any type, so one callable serves every fold.
template<typename IApplyFunction>
struct tree_fold_callable {
    tree_fold_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    std::any fold_tree(const function_value& step, const std::any& base, const integer_tree& folded, record& owner,
                       size_t& remaining_steps) const;

    IApplyFunction& apply_function_;
};

#define TREE_FOLD_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define TREE_FOLD_CALLABLE tree_fold_callable<IApplyFunction>

TREE_FOLD_CALLABLE_TEMPLATE
TREE_FOLD_CALLABLE::tree_fold_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

TREE_FOLD_CALLABLE_TEMPLATE
std::any TREE_FOLD_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    return fold_tree(std::any_cast<const function_value&>(arguments[0]), arguments[1],
                     std::any_cast<const integer_tree&>(arguments[2]), owner, remaining_steps);
}

TREE_FOLD_CALLABLE_TEMPLATE
std::any TREE_FOLD_CALLABLE::fold_tree(const function_value& step, const std::any& base, const integer_tree& folded,
                                       record& owner, size_t& remaining_steps) const {
    if (folded.node == nullptr) return base;
    const std::any left = fold_tree(step, base, folded.node->left, owner, remaining_steps);
    const std::any right = fold_tree(step, base, folded.node->right, owner, remaining_steps);
    return apply_function_.apply_function(step, owner, remaining_steps, {std::any(folded.node->value), left, right});
}

#undef TREE_FOLD_CALLABLE_TEMPLATE
#undef TREE_FOLD_CALLABLE

#endif
