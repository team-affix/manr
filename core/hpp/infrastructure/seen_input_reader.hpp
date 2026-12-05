#ifndef SEEN_INPUT_READER_HPP
#define SEEN_INPUT_READER_HPP

#include <any>
#include <typeindex>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"
#include "value_objects/node.hpp"
#include "value_objects/data_set.hpp"

// Reads a cut's seen inputs off the recorded tables, row by row: on each row, the output of the node at each severed
// edge's position, then, if it reads them, its context's input row; the outputs are the column of the node at its root.
// Rows are not deduplicated.
template<typename IFindInputs, typename IGetBodyRoot, typename ILocateNode, typename IGetNodeOutputColumn,
         typename IGetContextInputRows>
struct seen_input_reader {
    seen_input_reader(IFindInputs& find_inputs, IGetBodyRoot& get_body_root, ILocateNode& locate_node,
                      IGetNodeOutputColumn& get_node_output_column, IGetContextInputRows& get_context_input_rows);
    data_set read_seen_inputs(const cut& c);
private:
    static std::type_index type_of(const cut& c, const node* e);

    IFindInputs& find_inputs_;
    IGetBodyRoot& get_body_root_;
    ILocateNode& locate_node_;
    IGetNodeOutputColumn& get_node_output_column_;
    IGetContextInputRows& get_context_input_rows_;
};

#define SEEN_INPUT_READER_TEMPLATE template<typename IFindInputs, typename IGetBodyRoot, typename ILocateNode, \
                                            typename IGetNodeOutputColumn, typename IGetContextInputRows>
#define SEEN_INPUT_READER \
    seen_input_reader<IFindInputs, IGetBodyRoot, ILocateNode, IGetNodeOutputColumn, IGetContextInputRows>

SEEN_INPUT_READER_TEMPLATE
SEEN_INPUT_READER::seen_input_reader(IFindInputs& find_inputs, IGetBodyRoot& get_body_root, ILocateNode& locate_node,
                                     IGetNodeOutputColumn& get_node_output_column,
                                     IGetContextInputRows& get_context_input_rows)
    : find_inputs_(find_inputs)
    , get_body_root_(get_body_root)
    , locate_node_(locate_node)
    , get_node_output_column_(get_node_output_column)
    , get_context_input_rows_(get_context_input_rows) {}

SEEN_INPUT_READER_TEMPLATE
data_set SEEN_INPUT_READER::read_seen_inputs(const cut& c) {
    const body_id body = std::get<body_id>(c.body->implementation);
    const cut_inputs inputs = find_inputs_.find_inputs(c);
    const node* body_root = get_body_root_.get(body);
    const node* root = locate_node_.locate(body_root, c.root);
    data_set found{
        .input_types = {},
        .output_type = type_of(c, root),
        .inputs = {},
        .outputs = get_node_output_column_.get_node_output_column(body, root),
    };

    std::vector<const std::vector<std::any>*> edge_columns;
    for (const position& at : inputs.edges) {
        const node* edge = locate_node_.locate(body_root, at);
        found.input_types.push_back(type_of(c, edge));
        edge_columns.push_back(&get_node_output_column_.get_node_output_column(body, edge));
    }
    const std::vector<std::type_index>& parameter_types = c.body->signature.parameter_types;
    if (inputs.reads_arguments)
        found.input_types.insert(found.input_types.end(), parameter_types.begin(), parameter_types.end());

    const std::vector<std::vector<std::any>>* arguments =
        inputs.reads_arguments ? &get_context_input_rows_.get_context_input_rows(body) : nullptr;
    for (size_t row = 0; row < found.outputs.size(); ++row) {
        std::vector<std::any> values;
        for (const std::vector<std::any>* column : edge_columns)
            values.push_back(column->at(row));
        if (arguments != nullptr)
            values.insert(values.end(), arguments->at(row).begin(), arguments->at(row).end());
        found.inputs.push_back(std::move(values));
    }
    return found;
}

SEEN_INPUT_READER_TEMPLATE
std::type_index SEEN_INPUT_READER::type_of(const cut& c, const node* e) {
    if (const node::param* param = std::get_if<node::param>(&e->content))
        return c.body->signature.parameter_types.at(param->index);
    return std::get<node::call>(e->content).definition->signature.return_type;
}

#undef SEEN_INPUT_READER_TEMPLATE
#undef SEEN_INPUT_READER

#endif
