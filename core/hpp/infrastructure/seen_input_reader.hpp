#ifndef SEEN_INPUT_READER_HPP
#define SEEN_INPUT_READER_HPP

#include <any>
#include <typeindex>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"
#include "value_objects/data_set.hpp"

// Reads a cut's seen inputs off the trace, row by row: on each row, the output of each node across its severed edges,
// then, if it reads them, its body's arguments; the output is the top's column. Rows are not deduplicated.
template<typename IFindInputs, typename IGetColumn, typename IGetArguments>
struct seen_input_reader {
    seen_input_reader(IFindInputs& find_inputs, IGetColumn& get_column, IGetArguments& get_arguments);
    data_set read_seen_inputs(const cut& c);
private:
    static std::type_index type_of(const cut& c, const node* e);

    IFindInputs& find_inputs_;
    IGetColumn& get_column_;
    IGetArguments& get_arguments_;
};

#define SEEN_INPUT_READER_TEMPLATE template<typename IFindInputs, typename IGetColumn, typename IGetArguments>
#define SEEN_INPUT_READER seen_input_reader<IFindInputs, IGetColumn, IGetArguments>

SEEN_INPUT_READER_TEMPLATE
SEEN_INPUT_READER::seen_input_reader(IFindInputs& find_inputs, IGetColumn& get_column, IGetArguments& get_arguments)
    : find_inputs_(find_inputs)
    , get_column_(get_column)
    , get_arguments_(get_arguments) {}

SEEN_INPUT_READER_TEMPLATE
data_set SEEN_INPUT_READER::read_seen_inputs(const cut& c) {
    const body_id body = std::get<body_id>(c.body->implementation);
    const cut_inputs inputs = find_inputs_.find_inputs(c);
    data_set found{
        .input_types = {},
        .output_type = type_of(c, c.top),
        .inputs = {},
        .outputs = get_column_.get_column(body, c.top),
    };

    std::vector<const std::vector<std::any>*> edge_columns;
    for (const node* edge : inputs.edges) {
        found.input_types.push_back(type_of(c, edge));
        edge_columns.push_back(&get_column_.get_column(body, edge));
    }
    const std::vector<std::type_index>& parameter_types = c.body->signature.parameter_types;
    if (inputs.reads_arguments)
        found.input_types.insert(found.input_types.end(), parameter_types.begin(), parameter_types.end());

    const std::vector<std::vector<std::any>>* arguments =
        inputs.reads_arguments ? &get_arguments_.get_arguments(body) : nullptr;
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
