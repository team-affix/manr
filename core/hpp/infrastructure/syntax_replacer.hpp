#ifndef SYNTAX_REPLACER_HPP
#define SYNTAX_REPLACER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_call.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Replaces a cut's syntax by one call: a new call node to the definition takes the cut root's slot, with the cut's
// inputs as its children (the edges, then, if the cut read the expression's arguments, a new param node for each),
// and the cut's interior is erased.
template<typename IMakeId, typename IReplaceNode>
struct syntax_replacer {
    syntax_replacer(IMakeId& make_id, IReplaceNode& replace_node);
    cut_call replace_syntax(const cut& replaced, const cut_region& region,
                            std::shared_ptr<const function_definition> definition);
private:
    IMakeId& make_id_;
    IReplaceNode& replace_node_;
};

#define SYNTAX_REPLACER_TEMPLATE template<typename IMakeId, typename IReplaceNode>
#define SYNTAX_REPLACER syntax_replacer<IMakeId, IReplaceNode>

SYNTAX_REPLACER_TEMPLATE
SYNTAX_REPLACER::syntax_replacer(IMakeId& make_id, IReplaceNode& replace_node)
    : make_id_(make_id)
    , replace_node_(replace_node) {}

SYNTAX_REPLACER_TEMPLATE
cut_call SYNTAX_REPLACER::replace_syntax(const cut& replaced, const cut_region& region,
                                         std::shared_ptr<const function_definition> definition) {
    expression& e = *replaced.expression;
    cut_call call{.call_node = make_id_.make_id(), .param_nodes = {}};
    const size_t argument_count = region.reads_arguments ? e.parameter_types.size() : 0;
    for (size_t index = 0; index < argument_count; ++index) {
        const node_id param_node = make_id_.make_id();
        e.nodes.emplace(param_node, node{.content = node::param{.index = index}});
        call.param_nodes.push_back(param_node);
    }
    std::vector<node_id> children = region.edges;
    children.insert(children.end(), call.param_nodes.begin(), call.param_nodes.end());
    e.nodes.emplace(call.call_node,
                    node{.content = node::call{.definition = std::move(definition), .children = std::move(children)}});
    replace_node_.replace_node(e, replaced.root, call.call_node);
    for (const node_id inside : region.interior)
        e.nodes.erase(inside);
    return call;
}

#undef SYNTAX_REPLACER_TEMPLATE
#undef SYNTAX_REPLACER

#endif
