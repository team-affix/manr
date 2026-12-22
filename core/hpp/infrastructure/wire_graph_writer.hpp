#ifndef WIRE_GRAPH_WRITER_HPP
#define WIRE_GRAPH_WRITER_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/wire_graph_node.hpp"

// Writes a graph of wires as one expression, a root for each of `roots` (wire indices), giving each wire the roots
// reach one node with a fresh ID: a wire several calls read is one node they share. Wires no root reaches are left out.
template<typename IMakeId>
struct wire_graph_writer {
    wire_graph_writer(IMakeId& make_id);
    std::shared_ptr<expression> write_graph(size_t parameter_count, const std::vector<wire_graph_node>& wires,
                                            const std::vector<size_t>& roots) const;
private:
    node_id write_wire(expression& e, const std::vector<wire_graph_node>& wires, size_t index,
                       std::map<size_t, node_id>& written) const;

    IMakeId& make_id_;
};

#define WIRE_GRAPH_WRITER_TEMPLATE template<typename IMakeId>
#define WIRE_GRAPH_WRITER wire_graph_writer<IMakeId>

WIRE_GRAPH_WRITER_TEMPLATE
WIRE_GRAPH_WRITER::wire_graph_writer(IMakeId& make_id)
    : make_id_(make_id) {}

WIRE_GRAPH_WRITER_TEMPLATE
std::shared_ptr<expression> WIRE_GRAPH_WRITER::write_graph(size_t parameter_count,
                                                           const std::vector<wire_graph_node>& wires,
                                                           const std::vector<size_t>& roots) const {
    const std::shared_ptr<expression> e =
        std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
    std::map<size_t, node_id> written;
    for (const size_t root : roots)
        e->roots.push_back(write_wire(*e, wires, root, written));
    return e;
}

// Recursive: one level per wire below.
WIRE_GRAPH_WRITER_TEMPLATE
node_id WIRE_GRAPH_WRITER::write_wire(expression& e, const std::vector<wire_graph_node>& wires, size_t index,
                                      std::map<size_t, node_id>& written) const {
    const auto found = written.find(index);
    if (found != written.end()) return found->second;
    const wire_graph_node& wire = wires.at(index);
    if (const wire_graph_node::param* const param = std::get_if<wire_graph_node::param>(&wire.content)) {
        const node_id id = make_id_.make_id();
        e.nodes.emplace(id, node{.content = node::param{.index = param->index}});
        written.emplace(index, id);
        return id;
    }
    const wire_graph_node::call& call = std::get<wire_graph_node::call>(wire.content);
    std::vector<node_id> children;
    for (const size_t child : call.children)
        children.push_back(write_wire(e, wires, child, written));
    const node_id id = make_id_.make_id();
    e.nodes.emplace(id, node{.content = node::call{.definition = call.definition, .children = std::move(children)}});
    written.emplace(index, id);
    return id;
}

#undef WIRE_GRAPH_WRITER_TEMPLATE
#undef WIRE_GRAPH_WRITER

#endif
