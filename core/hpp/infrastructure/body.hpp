#ifndef BODY_HPP
#define BODY_HPP

#include <optional>
#include <unordered_map>
#include <vector>
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/type.hpp"

// The syntax of one function: the types of its parameters and a tree of nodes. Its address is the function's identity.
// The body alone knows each node's parent, so a parent and its children cannot disagree: inserting a node makes it the
// parent of its children, erasing it leaves the children it still has without one, and replacing a node puts another
// in its slot. A caller editing a body must leave it a tree under the root; in between it need not be.
struct body {
    body(std::vector<const type*> parameter_types);
    const std::vector<const type*>& get_parameter_types() const;
    node_id get_root() const;
    void set_root(node_id root);
    const node& get_node(node_id id) const;
    const std::unordered_map<node_id, node>& get_nodes() const;
    void insert_node(node_id id, node inserted);
    void erase_node(node_id id);
    void replace_node(node_id replaced, node_id replacement);
private:
    using node_map_t = std::unordered_map<node_id, node>;
    using parent_map_t = std::unordered_map<node_id, node_id>;

    std::vector<const type*> parameter_types_;
    std::optional<node_id> root_;
    node_map_t nodes_;
    parent_map_t parents_;
};

#endif
