#ifndef CUT_SYNTAX_EXTRACTOR_HPP
#define CUT_SYNTAX_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/body.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Extracts a cut's syntax into a helper: a new body made of copies of the interior, with new IDs, whose params are the
// cut's inputs (a param for each edge, then the body's own), gets a definition, and a call to it replaces the cut.
template<typename IMakeNodeId, typename IMakeBodyDefinition, typename IReplaceSyntax>
struct cut_syntax_extractor {
    cut_syntax_extractor(IMakeNodeId& make_node_id, IMakeBodyDefinition& make_body_definition,
                         IReplaceSyntax& replace_syntax);
    extracted_cut extract_syntax(const cut& extracted, const cut_region& region, const function_signature& signature,
                                 std::string name);
private:
    using map_t = std::unordered_map<node_id, size_t>;

    node_id copy_node(const body& source, body& helper, node_id id, const map_t& edge_indexes, extracted_cut& made);

    IMakeNodeId& make_node_id_;
    IMakeBodyDefinition& make_body_definition_;
    IReplaceSyntax& replace_syntax_;
};

#define CUT_SYNTAX_EXTRACTOR_TEMPLATE \
    template<typename IMakeNodeId, typename IMakeBodyDefinition, typename IReplaceSyntax>
#define CUT_SYNTAX_EXTRACTOR cut_syntax_extractor<IMakeNodeId, IMakeBodyDefinition, IReplaceSyntax>

CUT_SYNTAX_EXTRACTOR_TEMPLATE
CUT_SYNTAX_EXTRACTOR::cut_syntax_extractor(IMakeNodeId& make_node_id, IMakeBodyDefinition& make_body_definition,
                                           IReplaceSyntax& replace_syntax)
    : make_node_id_(make_node_id)
    , make_body_definition_(make_body_definition)
    , replace_syntax_(replace_syntax) {}

CUT_SYNTAX_EXTRACTOR_TEMPLATE
extracted_cut CUT_SYNTAX_EXTRACTOR::extract_syntax(const cut& extracted, const cut_region& region,
                                                   const function_signature& signature, std::string name) {
    map_t edge_indexes;
    for (size_t index = 0; index < region.edges.size(); ++index)
        edge_indexes.emplace(region.edges[index], index);

    const std::shared_ptr<body> helper_body = std::make_shared<body>(signature.parameter_types);
    extracted_cut made{.helper = nullptr,
                       .helper_body = helper_body,
                       .planted = {},
                       .copied = {},
                       .edge_params = std::vector<node_id>(region.edges.size())};
    helper_body->set_root(copy_node(*extracted.body, *helper_body, extracted.root, edge_indexes, made));
    made.helper = make_body_definition_.make_body_definition(std::move(name), helper_body);
    made.planted = replace_syntax_.replace_syntax(extracted, region, made.helper);
    return made;
}

// Copies the subtree at `id` into the helper and returns the copy. An edge becomes the param of its place among the
// edges; a param of the source body moves past the edges' params.
CUT_SYNTAX_EXTRACTOR_TEMPLATE
node_id CUT_SYNTAX_EXTRACTOR::copy_node(const body& source, body& helper, node_id id, const map_t& edge_indexes,
                                        extracted_cut& made) {
    const node_id copy = make_node_id_.make_node_id();
    const auto edge = edge_indexes.find(id);
    if (edge != edge_indexes.end()) {
        helper.insert_node(copy, node{.content = node::param{.index = edge->second}});
        made.edge_params[edge->second] = copy;
        return copy;
    }

    made.copied.emplace_back(id, copy);
    const node& copied = source.get_node(id);
    if (const node::param* param = std::get_if<node::param>(&copied.content)) {
        helper.insert_node(copy, node{.content = node::param{.index = edge_indexes.size() + param->index}});
        return copy;
    }
    const node::call* call = std::get_if<node::call>(&copied.content);
    if (call == nullptr) {
        helper.insert_node(copy, copied);
        return copy;
    }
    std::vector<node_id> children;
    children.reserve(call->children.size());
    for (const node_id child : call->children)
        children.push_back(copy_node(source, helper, child, edge_indexes, made));
    helper.insert_node(copy,
                       node{.content = node::call{.definition = call->definition, .children = std::move(children)}});
    return copy;
}

#undef CUT_SYNTAX_EXTRACTOR_TEMPLATE
#undef CUT_SYNTAX_EXTRACTOR

#endif
