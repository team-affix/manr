#include "runtime/tracing_evaluator_runtime.hpp"

tracing_evaluator_runtime::tracing_evaluator_runtime(function_pool& bodies, context_input_row_table& context_input_rows,
                                                     node_output_column_table& node_output_columns)
    : manifest_(bodies, context_input_rows, node_output_columns) {}

std::any tracing_evaluator_runtime::evaluate(body_id body, const node* root, const std::vector<std::any>& arguments) {
    return manifest_.evaluator_.evaluate(body, root, arguments);
}
