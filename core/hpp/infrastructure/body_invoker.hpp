#ifndef BODY_INVOKER_HPP
#define BODY_INVOKER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/body.hpp"
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/record.hpp"

// The callable of a body's definition: evaluates the body, which it keeps alive, on the arguments, gives the
// invocation to the record being computed, and returns the value of the body's root.
template<typename IEvaluate>
struct body_invoker {
    body_invoker(IEvaluate& evaluate, std::shared_ptr<body> invoked);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IEvaluate& evaluate_;
    std::shared_ptr<body> invoked_;
};

#define BODY_INVOKER_TEMPLATE template<typename IEvaluate>
#define BODY_INVOKER body_invoker<IEvaluate>

BODY_INVOKER_TEMPLATE
BODY_INVOKER::body_invoker(IEvaluate& evaluate, std::shared_ptr<body> invoked)
    : evaluate_(evaluate)
    , invoked_(std::move(invoked)) {}

BODY_INVOKER_TEMPLATE
std::any BODY_INVOKER::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const size_t parameter_count = invoked_->get_parameter_types().size();
    std::unique_ptr<invocation, invocation_releaser> made =
        evaluate_.evaluate(invoked_, std::vector<std::any>(arguments, arguments + parameter_count), remaining_steps);
    std::any output = made->get_record(invoked_->get_root()).output;
    owner.subcalls.push_back(std::move(made));
    return output;
}

#undef BODY_INVOKER_TEMPLATE
#undef BODY_INVOKER

#endif
