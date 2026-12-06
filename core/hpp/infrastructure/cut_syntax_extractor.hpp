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
    const body& source = *extracted.body;
    const std::shared_ptr<body> helper_body = std::make_shared<body>(signature.parameter_types);
    extracted_cut made{
        .helper = nullptr, .helper_body = helper_body, .planted = {}, .copied = {}, .edge_params = {}};

    // An edge becomes the helper's param of its place among the edges.
    std::unordered_map<node_id, node_id> copies;
    for (size_t index = 0; index < region.edges.size(); ++index) {
        const node_id edge_param = make_node_id_.make_node_id();
        helper_body->insert_node(edge_param, node{.content = node::param{.index = index}});
        made.edge_params.push_back(edge_param);
        copies.emplace(region.edges[index], edge_param);
    }
    for (const node_id inside : region.interior) {
        const node_id copy = make_node_id_.make_node_id();
        made.copied.emplace_back(inside, copy);
        copies.emplace(inside, copy);
    }

    // The interior lists parents first, so its reverse inserts every node after its children. A param of the source
    // body moves past the edges' params.
    for (auto copied = made.copied.rbegin(); copied != made.copied.rend(); ++copied) {
        node content = source.get_node(copied->first);
        if (node::param* param = std::get_if<node::param>(&content.content)) param->index += region.edges.size();
        if (node::call* call = std::get_if<node::call>(&content.content))
            for (node_id& child : call->children)
                child = copies.at(child);
        helper_body->insert_node(copied->second, std::move(content));
    }
    helper_body->set_root(copies.at(extracted.root));

    made.helper = make_body_definition_.make_body_definition(std::move(name), helper_body);
    made.planted = replace_syntax_.replace_syntax(extracted, region, made.helper);
    return made;
}

#undef CUT_SYNTAX_EXTRACTOR_TEMPLATE
#undef CUT_SYNTAX_EXTRACTOR

#endif
