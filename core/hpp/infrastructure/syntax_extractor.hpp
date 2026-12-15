#ifndef SYNTAX_EXTRACTOR_HPP
#define SYNTAX_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Extracts a cut's syntax into a helper: a new expression made of copies of the interior, with new IDs, whose params
// are the cut's inputs (a param for each edge, then the expression's own), gets a definition, and a call to it
// replaces the cut.
template<typename IMakeId, typename IMakeDefinition, typename IReplaceSyntax>
struct syntax_extractor {
    syntax_extractor(IMakeId& make_id, IMakeDefinition& make_definition, IReplaceSyntax& replace_syntax);
    extracted_cut extract_syntax(const cut& extracted, const cut_region& region, const function_signature& signature,
                                 std::string name);
private:
    IMakeId& make_id_;
    IMakeDefinition& make_definition_;
    IReplaceSyntax& replace_syntax_;
};

#define SYNTAX_EXTRACTOR_TEMPLATE template<typename IMakeId, typename IMakeDefinition, typename IReplaceSyntax>
#define SYNTAX_EXTRACTOR syntax_extractor<IMakeId, IMakeDefinition, IReplaceSyntax>

SYNTAX_EXTRACTOR_TEMPLATE
SYNTAX_EXTRACTOR::syntax_extractor(IMakeId& make_id, IMakeDefinition& make_definition,
                                   IReplaceSyntax& replace_syntax)
    : make_id_(make_id)
    , make_definition_(make_definition)
    , replace_syntax_(replace_syntax) {}

SYNTAX_EXTRACTOR_TEMPLATE
extracted_cut SYNTAX_EXTRACTOR::extract_syntax(const cut& extracted, const cut_region& region,
                                               const function_signature& signature, std::string name) {
    const expression& source = *extracted.expression;
    const std::shared_ptr<expression> helper_expression = std::make_shared<expression>(
        expression{.parameter_count = signature.parameter_count, .roots = {}, .nodes = {}});
    extracted_cut made{.helper = nullptr, .call = {}, .copied = {}, .edge_params = {}};
    // An edge becomes the helper's param of its place among the edges.
    std::unordered_map<node_id, node_id> copies;
    for (size_t index = 0; index < region.edges.size(); ++index) {
        const node_id edge_param = make_id_.make_id();
        helper_expression->nodes.emplace(edge_param, node{.content = node::param{.index = index}});
        made.edge_params.push_back(edge_param);
        copies.emplace(region.edges[index], edge_param);
    }
    for (const node_id inside : region.interior) {
        const node_id copy = make_id_.make_id();
        made.copied.emplace_back(inside, copy);
        copies.emplace(inside, copy);
    }
    // A param of the source expression moves past the edges' params.
    for (const auto& [inside, copy] : made.copied) {
        node content = source.nodes.at(inside);
        if (node::param* param = std::get_if<node::param>(&content.content)) param->index += region.edges.size();
        if (node::call* call = std::get_if<node::call>(&content.content))
            for (node_id& child : call->children)
                child = copies.at(child);
        helper_expression->nodes.emplace(copy, std::move(content));
    }
    helper_expression->roots.push_back(copies.at(extracted.root));
    made.helper = make_definition_.make_definition(std::move(name), helper_expression);
    made.call = replace_syntax_.replace_syntax(extracted, region, made.helper);
    return made;
}

#undef SYNTAX_EXTRACTOR_TEMPLATE
#undef SYNTAX_EXTRACTOR

#endif
