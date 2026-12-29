#ifndef WIDENING_POLICY_HPP
#define WIDENING_POLICY_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "value_objects/choice_options.hpp"
#include "debug_assert.hpp"

// Chooses among only some of a tree node's options, more of them the more the node is visited (progressive widening):
// a node visited N times opens max(1, constant * N^exponent) options, or every option it has if fewer. Options open in
// order of their weight, the heaviest first, and of their place among equals (with no weights, in order): an option
// of no weight is no option. A node reached again is offered the same options, so the same options open; that every
// option open is still one is checked. The policy it wraps chooses among the open options, which are all it sees.
template<typename IGetVisits, typename IGetChildren, typename IAddChild, typename IPolicyChoose>
struct widening_policy {
    widening_policy(IGetVisits& get_visits, IGetChildren& get_children, IAddChild& add_child, IPolicyChoose& policy,
                    double widening_constant, double widening_exponent);
    size_t policy_choose(const uint64_t& node, const choice_options& get_choice_count,
                         const choice_options& get_choice_at);
private:
    // The heaviest option not open yet, the first among equals.
    static size_t find_next_option(const choice_options& options, const std::vector<size_t>& open);
    static bool is_open_to(const choice_options& options, const std::vector<size_t>& open, size_t option);
    IGetVisits& get_visits_;
    IGetChildren& get_children_;
    IAddChild& add_child_;
    IPolicyChoose& policy_;
    double widening_constant_;
    double widening_exponent_;
};

#define WIDENING_POLICY_TEMPLATE                                                                                     \
    template<typename IGetVisits, typename IGetChildren, typename IAddChild, typename IPolicyChoose>
#define WIDENING_POLICY widening_policy<IGetVisits, IGetChildren, IAddChild, IPolicyChoose>

WIDENING_POLICY_TEMPLATE
WIDENING_POLICY::widening_policy(IGetVisits& get_visits, IGetChildren& get_children, IAddChild& add_child,
                                 IPolicyChoose& policy, double widening_constant, double widening_exponent)
    : get_visits_(get_visits)
    , get_children_(get_children)
    , add_child_(add_child)
    , policy_(policy)
    , widening_constant_(widening_constant)
    , widening_exponent_(widening_exponent) {}

WIDENING_POLICY_TEMPLATE
size_t WIDENING_POLICY::policy_choose(const uint64_t& node, const choice_options& get_choice_count,
                                      const choice_options&) {
    const choice_options& options = get_choice_count;
    const size_t weightless = static_cast<size_t>(std::count(options.weights.begin(), options.weights.end(), 0));
    const size_t valid = options.count - weightless;
    DEBUG_ASSERT(valid > 0);
    for (const size_t child : get_children_.get_children(node))
        DEBUG_ASSERT(child < options.count && (options.weights.empty() || options.weights[child] > 0));
    const double visits = static_cast<double>(get_visits_.get_visits(node));
    const double widened = widening_constant_ * std::pow(visits, widening_exponent_);
    const size_t allowed = std::min(valid, std::max<size_t>(1, static_cast<size_t>(widened)));
    while (get_children_.get_children(node).size() < allowed)
        add_child_.add_child(node, find_next_option(options, get_children_.get_children(node)));
    const std::vector<size_t>& open = get_children_.get_children(node);
    return policy_.policy_choose(node, open, open);
}

WIDENING_POLICY_TEMPLATE
size_t WIDENING_POLICY::find_next_option(const choice_options& options, const std::vector<size_t>& open) {
    size_t next = options.count;
    for (size_t option = 0; option < options.count; ++option) {
        if (!is_open_to(options, open, option)) continue;
        const bool heavier = next == options.count
                             || (!options.weights.empty() && options.weights[option] > options.weights[next]);
        if (heavier) next = option;
    }
    DEBUG_ASSERT(next < options.count);
    return next;
}

// Whether an option may be opened: it has weight, or no option has any, and it is not open already.
WIDENING_POLICY_TEMPLATE
bool WIDENING_POLICY::is_open_to(const choice_options& options, const std::vector<size_t>& open, size_t option) {
    const bool weighted = options.weights.empty() || options.weights[option] > 0;
    return weighted && std::find(open.begin(), open.end(), option) == open.end();
}

#undef WIDENING_POLICY_TEMPLATE
#undef WIDENING_POLICY

#endif
