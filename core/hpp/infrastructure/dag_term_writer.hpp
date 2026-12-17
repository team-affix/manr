#ifndef DAG_TERM_WRITER_HPP
#define DAG_TERM_WRITER_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"

// Writes terms as a new expression of shared syntax taking the given number of bits, one root per term in order:
// equal subterms, within a term or across terms, become one node, each with a new ID.
template<typename IMakeId>
struct dag_term_writer {
    dag_term_writer(IMakeId& make_id);
    std::shared_ptr<expression> write_terms(size_t parameter_count, const std::vector<term>& written) const;
private:
    using contents_t = std::map<node, node_id>;

    node_id write_node(expression& e, const term& written, contents_t& contents) const;
    IMakeId& make_id_;
};

#define DAG_TERM_WRITER_TEMPLATE template<typename IMakeId>
#define DAG_TERM_WRITER dag_term_writer<IMakeId>

DAG_TERM_WRITER_TEMPLATE
DAG_TERM_WRITER::dag_term_writer(IMakeId& make_id)
    : make_id_(make_id) {}

DAG_TERM_WRITER_TEMPLATE
std::shared_ptr<expression> DAG_TERM_WRITER::write_terms(size_t parameter_count,
                                                         const std::vector<term>& written) const {
    const std::shared_ptr<expression> e =
        std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
    contents_t contents;
    for (const term& root : written)
        e->roots.push_back(write_node(*e, root, contents));
    return e;
}

// Recursive.
DAG_TERM_WRITER_TEMPLATE
node_id DAG_TERM_WRITER::write_node(expression& e, const term& written, contents_t& contents) const {
    node content{.content = node::param{.index = 0}};
    if (const term::param* param = std::get_if<term::param>(&written.content)) {
        content = node{.content = node::param{.index = param->index}};
    } else {
        const term::call& call = std::get<term::call>(written.content);
        node::call made{.definition = call.definition, .children = {}};
        made.children.reserve(call.children.size());
        for (const term& child : call.children)
            made.children.push_back(write_node(e, child, contents));
        content = node{.content = std::move(made)};
    }
    const auto found = contents.find(content);
    if (found != contents.end()) return found->second;
    const node_id id = make_id_.make_id();
    contents.emplace(content, id);
    e.nodes.emplace(id, std::move(content));
    return id;
}

#undef DAG_TERM_WRITER_TEMPLATE
#undef DAG_TERM_WRITER

#endif
