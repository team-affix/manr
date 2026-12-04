#ifndef CUT_REPLACER_HPP
#define CUT_REPLACER_HPP

#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"
#include "value_objects/node.hpp"

// Replaces a cut's nodes with a candidate, in the body's entry in the function pool. The candidate's param `i` reads
// the cut's input `i`: the node across a severed edge, or, past those, an argument of the body, read through a param.
// A subtree whose edge the candidate does not read is no longer reachable from the body's root.
template<typename IFindInputs, typename IInternNode, typename ISubstitute, typename IReplace, typename IGetBodyRoot,
         typename ISetBodyRoot>
struct cut_replacer {
    cut_replacer(IFindInputs& find_inputs, IInternNode& intern_node, ISubstitute& substitute, IReplace& replace,
                 IGetBodyRoot& get_body_root, ISetBodyRoot& set_body_root);
    void replace_cut(const cut& c, const node* candidate);
private:
    IFindInputs& find_inputs_;
    IInternNode& intern_node_;
    ISubstitute& substitute_;
    IReplace& replace_;
    IGetBodyRoot& get_body_root_;
    ISetBodyRoot& set_body_root_;
};

#define CUT_REPLACER_TEMPLATE template<typename IFindInputs, typename IInternNode, typename ISubstitute, \
                                       typename IReplace, typename IGetBodyRoot, typename ISetBodyRoot>
#define CUT_REPLACER cut_replacer<IFindInputs, IInternNode, ISubstitute, IReplace, IGetBodyRoot, ISetBodyRoot>

CUT_REPLACER_TEMPLATE
CUT_REPLACER::cut_replacer(IFindInputs& find_inputs, IInternNode& intern_node, ISubstitute& substitute,
                           IReplace& replace, IGetBodyRoot& get_body_root, ISetBodyRoot& set_body_root)
    : find_inputs_(find_inputs)
    , intern_node_(intern_node)
    , substitute_(substitute)
    , replace_(replace)
    , get_body_root_(get_body_root)
    , set_body_root_(set_body_root) {}

CUT_REPLACER_TEMPLATE
void CUT_REPLACER::replace_cut(const cut& c, const node* candidate) {
    const cut_inputs inputs = find_inputs_.find_inputs(c);
    std::vector<const node*> sources = inputs.edges;
    const size_t argument_count = inputs.reads_arguments ? c.body->signature.parameter_types.size() : 0;
    for (size_t index = 0; index < argument_count; ++index)
        sources.push_back(intern_node_.intern(node{.content = node::param{.index = index}}));

    const node* placed = substitute_.substitute(candidate, sources);
    const body_id body = std::get<body_id>(c.body->implementation);
    set_body_root_.set(body, replace_.replace(get_body_root_.get(body), c.top, placed));
}

#undef CUT_REPLACER_TEMPLATE
#undef CUT_REPLACER

#endif
