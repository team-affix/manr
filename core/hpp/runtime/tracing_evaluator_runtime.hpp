#ifndef TRACING_EVALUATOR_RUNTIME_HPP
#define TRACING_EVALUATOR_RUNTIME_HPP

#include <any>
#include <vector>
#include "infrastructure/context_input_row_table.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_column_table.hpp"
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"
#include "value_objects/tracing_evaluator_manifest.hpp"

// Evaluates, appending every activation's arguments to its context's input rows and every node's output to the node's
// output column.
struct tracing_evaluator_runtime {
    tracing_evaluator_runtime(function_pool& bodies, context_input_row_table& context_input_rows,
                              node_output_column_table& node_output_columns);
    std::any evaluate(body_id body, const node* root, const std::vector<std::any>& arguments);
private:
    tracing_evaluator_manifest manifest_;
};

#endif
