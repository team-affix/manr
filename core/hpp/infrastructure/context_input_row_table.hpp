#ifndef CONTEXT_INPUT_ROW_TABLE_HPP
#define CONTEXT_INPUT_ROW_TABLE_HPP

#include <any>
#include <unordered_map>
#include <vector>
#include "value_objects/body_id.hpp"

// Each context's (each body's) inputs: one row per activation, holding the arguments it was called with. Within one
// context, the rows line up row for row with the node output columns.
struct context_input_row_table {
    context_input_row_table();
    void append_context_input_row(body_id body, const std::vector<std::any>& arguments);
    const std::vector<std::vector<std::any>>& get_context_input_rows(body_id body) const;
private:
    using rows_t = std::unordered_map<body_id, std::vector<std::vector<std::any>>>;

    rows_t rows_;
};

#endif
