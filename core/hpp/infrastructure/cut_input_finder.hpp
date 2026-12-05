#ifndef CUT_INPUT_FINDER_HPP
#define CUT_INPUT_FINDER_HPP

#include <algorithm>
#include <variant>
#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

// Finds a cut's inputs. Every leaf (a param, or a call with no children) takes all of its body's arguments as implicit
// inputs, so a cut that contains one reads the arguments. A call to a body is an atom: the walk never enters it.
// Every frontier position must lie strictly under the root and under no other frontier position.
template<typename IGetBodyRoot, typename ILocateNode>
struct cut_input_finder {
    cut_input_finder(IGetBodyRoot& get_body_root, ILocateNode& locate_node);
    cut_inputs find_inputs(const cut& c);
private:
    static void visit(const cut& c, const node* e, position& at, cut_inputs& found);

    IGetBodyRoot& get_body_root_;
    ILocateNode& locate_node_;
};

#define CUT_INPUT_FINDER_TEMPLATE template<typename IGetBodyRoot, typename ILocateNode>
#define CUT_INPUT_FINDER cut_input_finder<IGetBodyRoot, ILocateNode>

CUT_INPUT_FINDER_TEMPLATE
CUT_INPUT_FINDER::cut_input_finder(IGetBodyRoot& get_body_root, ILocateNode& locate_node)
    : get_body_root_(get_body_root)
    , locate_node_(locate_node) {}

CUT_INPUT_FINDER_TEMPLATE
cut_inputs CUT_INPUT_FINDER::find_inputs(const cut& c) {
    const bool root_is_outside = std::find(c.frontier.begin(), c.frontier.end(), c.root) != c.frontier.end();
    DEBUG_ASSERT(!root_is_outside);
    const node* body_root = get_body_root_.get(std::get<body_id>(c.body->implementation));
    cut_inputs found{.edges = {}, .reads_arguments = false};
    position at = c.root;
    visit(c, locate_node_.locate(body_root, c.root), at, found);
    DEBUG_ASSERT(found.edges.size() == c.frontier.size());
    return found;
}

CUT_INPUT_FINDER_TEMPLATE
void CUT_INPUT_FINDER::visit(const cut& c, const node* e, position& at, cut_inputs& found) {
    const bool outside = std::find(c.frontier.begin(), c.frontier.end(), at) != c.frontier.end();
    if (outside) {
        found.edges.push_back(at);
        return;
    }

    const node::call* call = std::get_if<node::call>(&e->content);
    const bool leaf = call == nullptr || call->children.empty();
    if (leaf) {
        found.reads_arguments = true;
        return;
    }

    for (size_t index = 0; index < call->children.size(); ++index) {
        at.steps.push_back(index);
        visit(c, call->children[index], at, found);
        at.steps.pop_back();
    }
}

#undef CUT_INPUT_FINDER_TEMPLATE
#undef CUT_INPUT_FINDER

#endif
