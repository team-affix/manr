#include "infrastructure/context_input_row_table.hpp"

context_input_row_table::context_input_row_table()
    : rows_() {}

void context_input_row_table::append_context_input_row(body_id body, const std::vector<std::any>& arguments) {
    rows_[body].push_back(arguments);
}

const std::vector<std::vector<std::any>>& context_input_row_table::get_context_input_rows(body_id body) const {
    return rows_.at(body);
}
