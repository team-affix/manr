#ifndef NODE_OUTPUT_CACHE_STACK_HPP
#define NODE_OUTPUT_CACHE_STACK_HPP

#include <any>
#include <unordered_map>
#include <vector>
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"

// The outputs of the nodes computed so far in each open activation: one frame per activation, innermost last. A frame
// is dropped when its activation ends. The body and arguments are not kept; they are in the signatures so that a
// wrapper around `push_frame` or `cache_node_output` can record them.
struct node_output_cache_stack {
    node_output_cache_stack();
    void push_frame(body_id body, const std::vector<std::any>& arguments);
    void pop_frame();
    const std::any* find_node_output(const node* e) const;
    void cache_node_output(body_id body, const node* e, const std::any& output);
private:
    using frame_t = std::unordered_map<const node*, std::any>;

    std::vector<frame_t> frames_;
};

#endif
