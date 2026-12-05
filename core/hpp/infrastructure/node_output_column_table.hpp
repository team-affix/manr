#ifndef NODE_OUTPUT_COLUMN_TABLE_HPP
#define NODE_OUTPUT_COLUMN_TABLE_HPP

#include <any>
#include <unordered_map>
#include <vector>
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"

// Each node's outputs in each context (a body): one column per node, one row per activation that computed it. Within
// one context, the columns line up row for row with the context input rows.
struct node_output_column_table {
    node_output_column_table();
    void append_node_output(body_id body, const node* e, const std::any& output);
    const std::vector<std::any>& get_node_output_column(body_id body, const node* e) const;
private:
    using column_map_t = std::unordered_map<const node*, std::vector<std::any>>;
    using columns_t = std::unordered_map<body_id, column_map_t>;

    columns_t columns_;
};

#endif
