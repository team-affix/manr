#ifndef EVALUATOR_HPP
#define EVALUATOR_HPP

#include <any>
#include <variant>
#include <vector>
#include "value_objects/body_id.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

// Runs syntax on values. Evaluating `root` as an activation of `body` pushes a frame for it, computes each node once
// (a node shared by several parents is found among the frame's cached outputs), and pops the frame. A call to a body
// is a new activation of that body, whose root the pool holds.
template<typename IGetBodyRoot, typename IPushFrame, typename IPopFrame, typename IFindNodeOutput,
         typename ICacheNodeOutput>
struct evaluator {
    evaluator(IGetBodyRoot& get_body_root, IPushFrame& push_frame, IPopFrame& pop_frame,
              IFindNodeOutput& find_node_output, ICacheNodeOutput& cache_node_output);
    std::any evaluate(body_id body, const node* root, const std::vector<std::any>& arguments);
private:
    std::any evaluate_node(body_id body, const node* e, const std::vector<std::any>& arguments);
    std::any compute(body_id body, const node* e, const std::vector<std::any>& arguments);

    IGetBodyRoot& get_body_root_;
    IPushFrame& push_frame_;
    IPopFrame& pop_frame_;
    IFindNodeOutput& find_node_output_;
    ICacheNodeOutput& cache_node_output_;
};

#define EVALUATOR_TEMPLATE template<typename IGetBodyRoot, typename IPushFrame, typename IPopFrame, \
                                    typename IFindNodeOutput, typename ICacheNodeOutput>
#define EVALUATOR evaluator<IGetBodyRoot, IPushFrame, IPopFrame, IFindNodeOutput, ICacheNodeOutput>

EVALUATOR_TEMPLATE
EVALUATOR::evaluator(IGetBodyRoot& get_body_root, IPushFrame& push_frame, IPopFrame& pop_frame,
                     IFindNodeOutput& find_node_output, ICacheNodeOutput& cache_node_output)
    : get_body_root_(get_body_root)
    , push_frame_(push_frame)
    , pop_frame_(pop_frame)
    , find_node_output_(find_node_output)
    , cache_node_output_(cache_node_output) {}

EVALUATOR_TEMPLATE
std::any EVALUATOR::evaluate(body_id body, const node* root, const std::vector<std::any>& arguments) {
    push_frame_.push_frame(body, arguments);
    const std::any output = evaluate_node(body, root, arguments);
    pop_frame_.pop_frame();
    return output;
}

EVALUATOR_TEMPLATE
std::any EVALUATOR::evaluate_node(body_id body, const node* e, const std::vector<std::any>& arguments) {
    if (const std::any* cached = find_node_output_.find_node_output(e)) return *cached;
    const std::any output = compute(body, e, arguments);
    cache_node_output_.cache_node_output(body, e, output);
    return output;
}

EVALUATOR_TEMPLATE
std::any EVALUATOR::compute(body_id body, const node* e, const std::vector<std::any>& arguments) {
    if (const node::param* param = std::get_if<node::param>(&e->content))
        return arguments.at(param->index);

    const node::call& call = std::get<node::call>(e->content);
    std::vector<std::any> values;
    values.reserve(call.children.size());
    for (const node* child : call.children)
        values.push_back(evaluate_node(body, child, arguments));

    const auto* primitive = std::get_if<function_definition::primitive>(&call.definition->implementation);
    if (primitive != nullptr) return (*primitive)(values.data());

    const body_id callee = std::get<body_id>(call.definition->implementation);
    return evaluate(callee, get_body_root_.get(callee), values);
}

#undef EVALUATOR_TEMPLATE
#undef EVALUATOR

#endif
