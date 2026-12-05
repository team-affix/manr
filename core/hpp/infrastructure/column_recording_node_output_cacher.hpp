#ifndef COLUMN_RECORDING_NODE_OUTPUT_CACHER_HPP
#define COLUMN_RECORDING_NODE_OUTPUT_CACHER_HPP

#include <any>
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"

// Caches a node's output in the current frame, then records it as the next row of that node's output column.
template<typename ICacheNodeOutput, typename IRecordOutput>
struct column_recording_node_output_cacher {
    column_recording_node_output_cacher(ICacheNodeOutput& cache_node_output, IRecordOutput& record_output);
    void cache_node_output(body_id body, const node* e, const std::any& output);
private:
    ICacheNodeOutput& cache_node_output_;
    IRecordOutput& record_output_;
};

#define COLUMN_RECORDING_NODE_OUTPUT_CACHER_TEMPLATE template<typename ICacheNodeOutput, typename IRecordOutput>
#define COLUMN_RECORDING_NODE_OUTPUT_CACHER column_recording_node_output_cacher<ICacheNodeOutput, IRecordOutput>

COLUMN_RECORDING_NODE_OUTPUT_CACHER_TEMPLATE
COLUMN_RECORDING_NODE_OUTPUT_CACHER::column_recording_node_output_cacher(ICacheNodeOutput& cache_node_output,
                                                                         IRecordOutput& record_output)
    : cache_node_output_(cache_node_output)
    , record_output_(record_output) {}

COLUMN_RECORDING_NODE_OUTPUT_CACHER_TEMPLATE
void COLUMN_RECORDING_NODE_OUTPUT_CACHER::cache_node_output(body_id body, const node* e, const std::any& output) {
    cache_node_output_.cache_node_output(body, e, output);
    record_output_.record_output(body, e, output);
}

#undef COLUMN_RECORDING_NODE_OUTPUT_CACHER_TEMPLATE
#undef COLUMN_RECORDING_NODE_OUTPUT_CACHER

#endif
