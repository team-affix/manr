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
// and the cut's interior is erased. Every node put in is indexed, then every node taken out unindexed, so what the
// model reaches stays known without walking it; what is written, and the nodes above it, are warmed.
template<typename IMakeId, typename IReplaceNode, typename IIndexNode, typename IUnindexNode,
         typename IWarmNeighbourhood>
struct syntax_replacer {
    syntax_replacer(IMakeId& make_id, IReplaceNode& replace_node, IIndexNode& index_node,
                    IUnindexNode& unindex_node, IWarmNeighbourhood& warm_neighbourhood);
    cut_call replace_syntax(const cut& replaced, const cut_region& region,
                            std::shared_ptr<const function_definition> definition);
private:
    IMakeId& make_id_;
    IReplaceNode& replace_node_;
    IIndexNode& index_node_;
    IUnindexNode& unindex_node_;
    IWarmNeighbourhood& warm_neighbourhood_;
};

#define SYNTAX_REPLACER_TEMPLATE \
    template<typename IMakeId, typename IReplaceNode, typename IIndexNode, typename IUnindexNode, \
             typename IWarmNeighbourhood>
#define SYNTAX_REPLACER syntax_replacer<IMakeId, IReplaceNode, IIndexNode, IUnindexNode, IWarmNeighbourhood>

SYNTAX_REPLACER_TEMPLATE
SYNTAX_REPLACER::syntax_replacer(IMakeId& make_id, IReplaceNode& replace_node, IIndexNode& index_node,
                                 IUnindexNode& unindex_node, IWarmNeighbourhood& warm_neighbourhood)
    : make_id_(make_id)
    , replace_node_(replace_node)
    , index_node_(index_node)
    , unindex_node_(unindex_node)
    , warm_neighbourhood_(warm_neighbourhood) {}

SYNTAX_REPLACER_TEMPLATE
cut_call SYNTAX_REPLACER::replace_syntax(const cut& replaced, const cut_region& region,
                                         std::shared_ptr<const function_definition> definition) {
    expression& e = *replaced.expression;
    cut_call call{.call_node = make_id_.make_id(), .param_nodes = {}};
    const size_t argument_count = region.reads_arguments ? e.parameter_count : 0;
    for (size_t index = 0; index < argument_count; ++index) {
        const node_id param_node = make_id_.make_id();
        e.nodes.emplace(param_node, node{.content = node::param{.index = index}});
        index_node_.index_node(e, param_node);
        call.param_nodes.push_back(param_node);
    }
    std::vector<node_id> children = region.edges;
    children.insert(children.end(), call.param_nodes.begin(), call.param_nodes.end());
    e.nodes.emplace(call.call_node,
                    node{.content = node::call{.definition = std::move(definition), .children = std::move(children)}});
    index_node_.index_node(e, call.call_node);
    replace_node_.replace_node(e, replaced.root, call.call_node);
    warm_neighbourhood_.warm_neighbourhood(e, call.call_node);
    for (const node_id inside : region.interior) {
        unindex_node_.unindex_node(e, inside);
        e.nodes.erase(inside);
    }
    return call;
}

#undef SYNTAX_REPLACER_TEMPLATE
#undef SYNTAX_REPLACER

#endif
