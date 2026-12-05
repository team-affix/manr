#ifndef CUT_REPLACER_HPP
#define CUT_REPLACER_HPP

#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"
#include "value_objects/node.hpp"

// Replaces a cut with a candidate, at the cut's root position, in the body's entry in the function pool. The
// candidate's param `i` reads the cut's input `i`: the node at a severed edge's position, or, past those, an argument
// of the body, read through a param. A subtree whose edge the candidate does not read is no longer reachable from the
// body's root.
template<typename IGetBodyRoot, typename IFindInputs, typename ILocateNode, typename IInternNode, typename ISubstitute,
         typename IReplace, typename ISetBodyRoot>
struct cut_replacer {
    cut_replacer(IGetBodyRoot& get_body_root, IFindInputs& find_inputs, ILocateNode& locate_node,
                 IInternNode& intern_node, ISubstitute& substitute, IReplace& replace, ISetBodyRoot& set_body_root);
    void replace_cut(const cut& c, const node* candidate);
private:
    IGetBodyRoot& get_body_root_;
    IFindInputs& find_inputs_;
    ILocateNode& locate_node_;
    IInternNode& intern_node_;
    ISubstitute& substitute_;
    IReplace& replace_;
    ISetBodyRoot& set_body_root_;
};

#define CUT_REPLACER_TEMPLATE template<typename IGetBodyRoot, typename IFindInputs, typename ILocateNode, \
                                       typename IInternNode, typename ISubstitute, typename IReplace, \
                                       typename ISetBodyRoot>
#define CUT_REPLACER cut_replacer<IGetBodyRoot, IFindInputs, ILocateNode, IInternNode, ISubstitute, IReplace, \
                                  ISetBodyRoot>

CUT_REPLACER_TEMPLATE
CUT_REPLACER::cut_replacer(IGetBodyRoot& get_body_root, IFindInputs& find_inputs, ILocateNode& locate_node,
                           IInternNode& intern_node, ISubstitute& substitute, IReplace& replace,
                           ISetBodyRoot& set_body_root)
    : get_body_root_(get_body_root)
    , find_inputs_(find_inputs)
    , locate_node_(locate_node)
    , intern_node_(intern_node)
    , substitute_(substitute)
    , replace_(replace)
    , set_body_root_(set_body_root) {}

CUT_REPLACER_TEMPLATE
void CUT_REPLACER::replace_cut(const cut& c, const node* candidate) {
    const context_id body = std::get<context_id>(c.body->implementation);
    const node* body_root = get_body_root_.get(body);
    const cut_inputs inputs = find_inputs_.find_inputs(c);
    std::vector<const node*> sources;
    for (const std::shared_ptr<const node_position>& at : inputs.edges)
        sources.push_back(locate_node_.locate(body_root, at));
    const size_t argument_count = inputs.reads_arguments ? c.body->signature.parameter_types.size() : 0;
    for (size_t index = 0; index < argument_count; ++index)
        sources.push_back(intern_node_.intern(node{.content = node::param{.index = index}}));

    const node* placed = substitute_.substitute(candidate, sources);
    set_body_root_.set(body, replace_.replace(body_root, c.root, placed));
}

#undef CUT_REPLACER_TEMPLATE
#undef CUT_REPLACER

#endif
