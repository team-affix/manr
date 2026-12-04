#ifndef EVALUATOR_HPP
#define EVALUATOR_HPP

#include <any>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/body_id.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

// Runs syntax on values. Evaluating `root` as an activation of `body` logs the arguments, then computes each node once
// per activation (a node shared by several parents is read back from the activation's cache) and logs its output. A
// call to a body is a new activation of that body, whose root the pool holds. Where the logs go is not its concern.
template<typename IGetBodyRoot, typename ILogOutput, typename ILogArguments>
struct evaluator {
    evaluator(IGetBodyRoot& get_body_root, ILogOutput& log_output, ILogArguments& log_arguments);
    std::any evaluate(body_id body, const node* root, const std::vector<std::any>& arguments);
private:
    using cache_t = std::unordered_map<const node*, std::any>;

    std::any evaluate_node(body_id body, const node* e, const std::vector<std::any>& arguments, cache_t& cache);
    std::any compute(body_id body, const node* e, const std::vector<std::any>& arguments, cache_t& cache);

    IGetBodyRoot& get_body_root_;
    ILogOutput& log_output_;
    ILogArguments& log_arguments_;
};

#define EVALUATOR_TEMPLATE template<typename IGetBodyRoot, typename ILogOutput, typename ILogArguments>
#define EVALUATOR evaluator<IGetBodyRoot, ILogOutput, ILogArguments>

EVALUATOR_TEMPLATE
EVALUATOR::evaluator(IGetBodyRoot& get_body_root, ILogOutput& log_output, ILogArguments& log_arguments)
    : get_body_root_(get_body_root)
    , log_output_(log_output)
    , log_arguments_(log_arguments) {}

EVALUATOR_TEMPLATE
std::any EVALUATOR::evaluate(body_id body, const node* root, const std::vector<std::any>& arguments) {
    log_arguments_.log_arguments(body, arguments);
    cache_t cache;
    return evaluate_node(body, root, arguments, cache);
}

EVALUATOR_TEMPLATE
std::any EVALUATOR::evaluate_node(body_id body, const node* e, const std::vector<std::any>& arguments,
                                  cache_t& cache) {
    const auto cached = cache.find(e);
    if (cached != cache.end()) return cached->second;

    const std::any output = compute(body, e, arguments, cache);
    cache.emplace(e, output);
    log_output_.log_output(body, e, output);
    return output;
}

EVALUATOR_TEMPLATE
std::any EVALUATOR::compute(body_id body, const node* e, const std::vector<std::any>& arguments, cache_t& cache) {
    if (const node::param* param = std::get_if<node::param>(&e->content))
        return arguments.at(param->index);

    const node::call& call = std::get<node::call>(e->content);
    std::vector<std::any> values;
    values.reserve(call.children.size());
    for (const node* child : call.children)
        values.push_back(evaluate_node(body, child, arguments, cache));

    const auto* primitive = std::get_if<function_definition::primitive>(&call.definition->implementation);
    if (primitive != nullptr) return (*primitive)(values.data());

    const body_id callee = std::get<body_id>(call.definition->implementation);
    return evaluate(callee, get_body_root_.get(callee), values);
}

#undef EVALUATOR_TEMPLATE
#undef EVALUATOR

#endif
