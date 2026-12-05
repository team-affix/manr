#ifndef EVALUATOR_HPP
#define EVALUATOR_HPP

#include <any>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/context_id.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/invocation.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_position.hpp"

// Runs syntax on values and returns the invocation it made: the output at every position under `root`, and the
// invocation each call to a body made, kept as a subcall at the call's position. A call to a body evaluates the
// callee's root, which the pool holds, as a new invocation of the callee's context. Each position is evaluated on its
// own, so a subterm at two positions is evaluated twice. `root` is explicit so that syntax outside the pool, a
// candidate, is run the same way.
template<typename IGetBodyRoot, typename IMakeInvocation, typename IMakeNodePosition>
struct evaluator {
    evaluator(IGetBodyRoot& get_body_root, IMakeInvocation& make_invocation, IMakeNodePosition& make_node_position);
    std::unique_ptr<invocation, invocation_releaser> evaluate(context_id context, const node* root,
                                                              std::vector<std::any> arguments);
private:
    std::any evaluate_position(invocation& made, const node* e, const std::shared_ptr<const node_position>& at);
    std::any compute(invocation& made, const node* e, const std::shared_ptr<const node_position>& at);

    IGetBodyRoot& get_body_root_;
    IMakeInvocation& make_invocation_;
    IMakeNodePosition& make_node_position_;
};

#define EVALUATOR_TEMPLATE template<typename IGetBodyRoot, typename IMakeInvocation, typename IMakeNodePosition>
#define EVALUATOR evaluator<IGetBodyRoot, IMakeInvocation, IMakeNodePosition>

EVALUATOR_TEMPLATE
EVALUATOR::evaluator(IGetBodyRoot& get_body_root, IMakeInvocation& make_invocation,
                     IMakeNodePosition& make_node_position)
    : get_body_root_(get_body_root)
    , make_invocation_(make_invocation)
    , make_node_position_(make_node_position) {}

EVALUATOR_TEMPLATE
std::unique_ptr<invocation, invocation_releaser> EVALUATOR::evaluate(context_id context, const node* root,
                                                                     std::vector<std::any> arguments) {
    std::unique_ptr<invocation, invocation_releaser> made =
        make_invocation_.make_invocation(context, std::move(arguments));
    evaluate_position(*made, root, nullptr);
    return made;
}

EVALUATOR_TEMPLATE
std::any EVALUATOR::evaluate_position(invocation& made, const node* e, const std::shared_ptr<const node_position>& at) {
    const std::any output = compute(made, e, at);
    made.outputs.emplace(at, output);
    return output;
}

EVALUATOR_TEMPLATE
std::any EVALUATOR::compute(invocation& made, const node* e, const std::shared_ptr<const node_position>& at) {
    if (const node::param* param = std::get_if<node::param>(&e->content))
        return made.arguments.at(param->index);

    const node::call& call = std::get<node::call>(e->content);
    std::vector<std::any> values;
    values.reserve(call.children.size());
    for (size_t index = 0; index < call.children.size(); ++index) {
        const std::shared_ptr<const node_position> child_at = make_node_position_.make_node_position(at, index);
        values.push_back(evaluate_position(made, call.children[index], child_at));
    }

    const auto* primitive = std::get_if<function_definition::primitive>(&call.definition->implementation);
    if (primitive != nullptr) return (*primitive)(values.data());

    const context_id callee = std::get<context_id>(call.definition->implementation);
    std::unique_ptr<invocation, invocation_releaser> subcall = evaluate(callee, get_body_root_.get(callee), values);
    const std::any output = subcall->outputs.at(nullptr);
    made.subcalls.emplace(at, std::move(subcall));
    return output;
}

#undef EVALUATOR_TEMPLATE
#undef EVALUATOR

#endif
