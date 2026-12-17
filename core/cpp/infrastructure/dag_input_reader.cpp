#include "infrastructure/dag_input_reader.hpp"

std::vector<node> dag_input_reader::read_inputs(const expression& e, const cut_region& region) const {
    std::vector<node> inputs;
    for (const node_id edge : region.edges)
        inputs.push_back(e.nodes.at(edge));
    const size_t argument_count = region.reads_arguments ? e.parameter_count : 0;
    for (size_t index = 0; index < argument_count; ++index)
        inputs.push_back(node{.content = node::param{.index = index}});
    return inputs;
}
