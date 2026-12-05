#ifndef TRACE_HPP
#define TRACE_HPP

#include <any>
#include <unordered_map>
#include <vector>
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"

// The record of evaluation: outputs only. Each node of each body has an output column, one row each time it was
// computed; each body has its argument rows, the outputs of its call boundary, one per activation. Within one body
// every column and the argument rows line up row for row.
struct trace {
    trace();
    void record_output(body_id body, const node* e, const std::any& value);
    void record_arguments(body_id body, const std::vector<std::any>& arguments);
    const std::vector<std::any>& get_column(body_id body, const node* e) const;
    const std::vector<std::vector<std::any>>& get_arguments(body_id body) const;
private:
    using column_map_t = std::unordered_map<const node*, std::vector<std::any>>;
    using columns_t = std::unordered_map<body_id, column_map_t>;
    using arguments_t = std::unordered_map<body_id, std::vector<std::vector<std::any>>>;

    columns_t columns_;
    arguments_t arguments_;
};

#endif
