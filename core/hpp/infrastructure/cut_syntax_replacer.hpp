#ifndef CUT_SYNTAX_REPLACER_HPP
#define CUT_SYNTAX_REPLACER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/body.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/planted_call.hpp"

// Replaces a cut's syntax by one call: a new call node to the definition takes the cut root's slot, with the cut's
// inputs as its children (the edges, then, if the cut read the body's arguments, a new param node for each), and the
// cut's interior is erased.
template<typename IMakeNodeId>
struct cut_syntax_replacer {
    cut_syntax_replacer(IMakeNodeId& make_node_id);
    planted_call replace_syntax(const cut& replaced, const cut_region& region,
                                std::shared_ptr<const function_definition> definition);
private:
    IMakeNodeId& make_node_id_;
};

#define CUT_SYNTAX_REPLACER_TEMPLATE template<typename IMakeNodeId>
#define CUT_SYNTAX_REPLACER cut_syntax_replacer<IMakeNodeId>

CUT_SYNTAX_REPLACER_TEMPLATE
CUT_SYNTAX_REPLACER::cut_syntax_replacer(IMakeNodeId& make_node_id)
    : make_node_id_(make_node_id) {}

CUT_SYNTAX_REPLACER_TEMPLATE
planted_call CUT_SYNTAX_REPLACER::replace_syntax(const cut& replaced, const cut_region& region,
                                                 std::shared_ptr<const function_definition> definition) {
    body& syntax = *replaced.body;
    planted_call planted{.call_node = make_node_id_.make_node_id(), .param_nodes = {}};
    const size_t argument_count = region.reads_arguments ? syntax.get_parameter_types().size() : 0;
    for (size_t index = 0; index < argument_count; ++index) {
        const node_id param_node = make_node_id_.make_node_id();
        syntax.insert_node(param_node, node{.content = node::param{.index = index}});
        planted.param_nodes.push_back(param_node);
    }

    std::vector<node_id> children = region.edges;
    children.insert(children.end(), planted.param_nodes.begin(), planted.param_nodes.end());
    syntax.insert_node(planted.call_node,
                       node{.content = node::call{.definition = std::move(definition),
                                                  .children = std::move(children)}});
    syntax.replace_node(replaced.root, planted.call_node);
    for (const node_id inside : region.interior)
        syntax.erase_node(inside);
    return planted;
}

#undef CUT_SYNTAX_REPLACER_TEMPLATE
#undef CUT_SYNTAX_REPLACER

#endif
