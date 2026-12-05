#ifndef CUT_INPUT_FINDER_HPP
#define CUT_INPUT_FINDER_HPP

#include <memory>
#include <unordered_set>
#include <variant>
#include "value_objects/cut.hpp"
#include "value_objects/cut_inputs.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

// Finds a cut's inputs. Every leaf (a param, or a call with no children) takes all of its body's arguments as implicit
// inputs, so a cut that contains one reads the arguments. A call to a body is an atom: the walk never enters it.
// Every frontier position must lie strictly under the root and under no other frontier position. Positions come
// from one pool, so they are compared by address.
template<typename IGetBodyRoot, typename ILocateNode, typename IMakeNodePosition>
struct cut_input_finder {
    cut_input_finder(IGetBodyRoot& get_body_root, ILocateNode& locate_node, IMakeNodePosition& make_node_position);
    cut_inputs find_inputs(const cut& c);
private:
    using position_set_t = std::unordered_set<std::shared_ptr<const node_position>>;

    void visit(const position_set_t& frontier, const node* e, const std::shared_ptr<const node_position>& at,
               cut_inputs& found);

    IGetBodyRoot& get_body_root_;
    ILocateNode& locate_node_;
    IMakeNodePosition& make_node_position_;
};

#define CUT_INPUT_FINDER_TEMPLATE template<typename IGetBodyRoot, typename ILocateNode, typename IMakeNodePosition>
#define CUT_INPUT_FINDER cut_input_finder<IGetBodyRoot, ILocateNode, IMakeNodePosition>

CUT_INPUT_FINDER_TEMPLATE
CUT_INPUT_FINDER::cut_input_finder(IGetBodyRoot& get_body_root, ILocateNode& locate_node,
                                   IMakeNodePosition& make_node_position)
    : get_body_root_(get_body_root)
    , locate_node_(locate_node)
    , make_node_position_(make_node_position) {}

CUT_INPUT_FINDER_TEMPLATE
cut_inputs CUT_INPUT_FINDER::find_inputs(const cut& c) {
    const position_set_t frontier(c.frontier.begin(), c.frontier.end());
    DEBUG_ASSERT(frontier.size() == c.frontier.size());
    DEBUG_ASSERT(!frontier.contains(c.root));
    const node* body_root = get_body_root_.get(std::get<context_id>(c.body->implementation));
    cut_inputs found{.edges = {}, .reads_arguments = false};
    visit(frontier, locate_node_.locate(body_root, c.root), c.root, found);
    DEBUG_ASSERT(found.edges.size() == c.frontier.size());
    return found;
}

CUT_INPUT_FINDER_TEMPLATE
void CUT_INPUT_FINDER::visit(const position_set_t& frontier, const node* e,
                             const std::shared_ptr<const node_position>& at, cut_inputs& found) {
    if (frontier.contains(at)) {
        found.edges.push_back(at);
        return;
    }

    const node::call* call = std::get_if<node::call>(&e->content);
    const bool leaf = call == nullptr || call->children.empty();
    if (leaf) {
        found.reads_arguments = true;
        return;
    }

    for (size_t index = 0; index < call->children.size(); ++index)
        visit(frontier, call->children[index], make_node_position_.make_node_position(at, index), found);
}

#undef CUT_INPUT_FINDER_TEMPLATE
#undef CUT_INPUT_FINDER

#endif
