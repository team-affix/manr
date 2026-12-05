#include "infrastructure/node_output_column_table.hpp"

node_output_column_table::node_output_column_table()
    : columns_() {}

void node_output_column_table::append_node_output(body_id body, const node* e, const std::any& output) {
    columns_[body][e].push_back(output);
}

const std::vector<std::any>& node_output_column_table::get_node_output_column(body_id body, const node* e) const {
    return columns_.at(body).at(e);
}
