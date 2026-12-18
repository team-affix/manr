#include "infrastructure/dag_input_reader.hpp"

#include <variant>

std::vector<dag_input> dag_input_reader::read_inputs(const expression& e, const cut_region& region) const {
    std::vector<dag_input> inputs;
    for (const node_id edge : region.edges)
        inputs.push_back(dag_input{.source = edge});
    if (!region.reads_arguments) return inputs;
    const size_t first_argument = inputs.size();
    for (size_t index = 0; index < e.parameter_count; ++index)
        inputs.push_back(dag_input{.source = node::param{.index = index}});
    for (const node_id inside : region.interior) {
        const node::param* const param = std::get_if<node::param>(&e.nodes.at(inside).content);
        if (param == nullptr) continue;
        dag_input& input = inputs.at(first_argument + param->index);
        const bool found_before = std::holds_alternative<node_id>(input.source);
        if (!found_before) input.source = inside;
    }
    return inputs;
}
