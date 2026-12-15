#ifndef CUT_COPIER_HPP
#define CUT_COPIER_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Copies a cut's syntax into a helper, touching nothing: a new expression made of copies of the interior, with new
// IDs, whose params are the cut's inputs (a param for each edge, then the expression's own), gets a definition.
template<typename IMakeId, typename IMakeDefinition>
struct cut_copier {
    cut_copier(IMakeId& make_id, IMakeDefinition& make_definition);
    copied_cut copy_cut(const cut& copied, const cut_region& region, const function_signature& signature,
                        std::string name) const;
private:
    IMakeId& make_id_;
    IMakeDefinition& make_definition_;
};

#define CUT_COPIER_TEMPLATE template<typename IMakeId, typename IMakeDefinition>
#define CUT_COPIER cut_copier<IMakeId, IMakeDefinition>

CUT_COPIER_TEMPLATE
CUT_COPIER::cut_copier(IMakeId& make_id, IMakeDefinition& make_definition)
    : make_id_(make_id)
    , make_definition_(make_definition) {}

CUT_COPIER_TEMPLATE
copied_cut CUT_COPIER::copy_cut(const cut& copied, const cut_region& region, const function_signature& signature,
                                std::string name) const {
    const expression& source = *copied.expression;
    const std::shared_ptr<expression> helper_expression = std::make_shared<expression>(
        expression{.parameter_count = signature.parameter_count, .roots = {}, .nodes = {}});
    copied_cut made{.helper = nullptr, .copied = {}, .edge_params = {}};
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
    helper_expression->roots.push_back(copies.at(copied.root));
    made.helper = make_definition_.make_definition(std::move(name), helper_expression);
    return made;
}

#undef CUT_COPIER_TEMPLATE
#undef CUT_COPIER

#endif
