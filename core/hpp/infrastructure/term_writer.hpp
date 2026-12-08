#ifndef TERM_WRITER_HPP
#define TERM_WRITER_HPP

#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Writes a term as a new expression with the given parameter types, giving every node a new ID.
template<typename IMakeId>
struct term_writer {
    term_writer(IMakeId& make_id);
    std::shared_ptr<expression> write_term(std::vector<const type*> parameter_types, const term& written) const;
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
std::shared_ptr<expression> TERM_WRITER::write_term(std::vector<const type*> parameter_types,
                                                    const term& written) const {
    const std::shared_ptr<expression> e =
        std::make_shared<expression>(expression{.parameter_types = std::move(parameter_types), .root = 0, .nodes = {}});
    e->root = write_node(*e, written);
    return e;
}

TERM_WRITER_TEMPLATE
node_id TERM_WRITER::write_node(expression& e, const term& written) const {
    const node_id id = make_id_.make_id();
    if (const term::param* param = std::get_if<term::param>(&written.content)) {
        e.nodes.emplace(id, node{.content = node::param{.index = param->index}});
        return id;
    }
    if (const term::reference* reference = std::get_if<term::reference>(&written.content)) {
        e.nodes.emplace(id, node{.content = node::reference{.definition = reference->definition}});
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
