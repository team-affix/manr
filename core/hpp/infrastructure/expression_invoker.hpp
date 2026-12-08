#ifndef EXPRESSION_INVOKER_HPP
#define EXPRESSION_INVOKER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

// The callable of an expression's definition: evaluates the expression, which it keeps alive, on the arguments, gives
// the evaluation to the record being computed, and returns the value of the expression's root.
template<typename IEvaluate>
struct expression_invoker {
    expression_invoker(IEvaluate& evaluate, std::shared_ptr<const expression> invoked);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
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
std::any EXPRESSION_INVOKER::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const size_t parameter_count = invoked_->parameter_types.size();
    std::unique_ptr<evaluation> made =
        evaluate_.evaluate(invoked_, std::vector<std::any>(arguments, arguments + parameter_count), remaining_steps);
    std::any output = made->records.at(invoked_->root).output;
    owner.evaluations.push_back(std::move(made));
    return output;
}

#undef EXPRESSION_INVOKER_TEMPLATE
#undef EXPRESSION_INVOKER

#endif
