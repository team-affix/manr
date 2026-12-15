#ifndef TERM_WRITER_HPP
#define TERM_WRITER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"

// Writes terms as a new expression taking the given number of bits, one root per term in order, giving every node
// a new ID.
template<typename IMakeId>
struct term_writer {
    term_writer(IMakeId& make_id);
    std::shared_ptr<expression> write_terms(size_t parameter_count, const std::vector<term>& written) const;
private:
    node_id write_node(expression& e, const term& written) const;

    IMakeId& make_id_;
};

#define TERM_WRITER_TEMPLATE template<typename IMakeId>
#define TERM_WRITER term_writer<IMakeId>

TERM_WRITER_TEMPLATE
TERM_WRITER::term_writer(IMakeId& make_id)
    : make_id_(make_id) {}

TERM_WRITER_TEMPLATE
std::shared_ptr<expression> TERM_WRITER::write_terms(size_t parameter_count, const std::vector<term>& written) const {
    const std::shared_ptr<expression> e =
        std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
    for (const term& root : written)
        e->roots.push_back(write_node(*e, root));
    return e;
}

TERM_WRITER_TEMPLATE
node_id TERM_WRITER::write_node(expression& e, const term& written) const {
    const node_id id = make_id_.make_id();
    if (const term::param* param = std::get_if<term::param>(&written.content)) {
        e.nodes.emplace(id, node{.content = node::param{.index = param->index}});
        return id;
    }
    const term::call& call = std::get<term::call>(written.content);
    std::vector<node_id> children;
    children.reserve(call.children.size());
    for (const term& child : call.children)
        children.push_back(write_node(e, child));
    e.nodes.emplace(id, node{.content = node::call{.definition = call.definition, .children = std::move(children)}});
    return id;
}

#undef TERM_WRITER_TEMPLATE
#undef TERM_WRITER

#endif
