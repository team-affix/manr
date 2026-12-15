#ifndef EXPRESSION_INVOKER_HPP
#define EXPRESSION_INVOKER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

// The callable of an expression's definition: evaluates the expression, which it keeps alive, on the arguments, gives
// the evaluation to the record being computed, and returns the bit of the expression's first root.
template<typename IEvaluate>
struct expression_invoker {
    expression_invoker(IEvaluate& evaluate, std::shared_ptr<const expression> invoked);
    bool operator()(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) const;
private:
    IEvaluate& evaluate_;
    std::shared_ptr<const expression> invoked_;
};

#define EXPRESSION_INVOKER_TEMPLATE template<typename IEvaluate>
#define EXPRESSION_INVOKER expression_invoker<IEvaluate>

EXPRESSION_INVOKER_TEMPLATE
EXPRESSION_INVOKER::expression_invoker(IEvaluate& evaluate, std::shared_ptr<const expression> invoked)
    : evaluate_(evaluate)
    , invoked_(std::move(invoked)) {}

EXPRESSION_INVOKER_TEMPLATE
bool EXPRESSION_INVOKER::operator()(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) const {
    std::unique_ptr<evaluation> made = evaluate_.evaluate(invoked_, arguments, remaining_steps);
    const bool output = made->records.at(invoked_->roots.front()).output;
    owner.evaluations.push_back(std::move(made));
    return output;
}

#undef EXPRESSION_INVOKER_TEMPLATE
#undef EXPRESSION_INVOKER

#endif
