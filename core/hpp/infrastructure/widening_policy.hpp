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
// a node visited N times opens max(1, constant * N^exponent) options, or every option it has if fewer. Each option
// opened is drawn among those not open yet, every one as likely, whatever its weight: an option of no weight is no
// option, and the weights say nothing else here. The draw is a number mixed from the node and how many options it has
// open, so a node reached again opens the same options. The policy it wraps chooses among the open options, which
// are all it sees.
template<typename IGetVisits, typename IGetChildren, typename IAddChild, typename IMixNumber, typename IPolicyChoose>
struct widening_policy {
    widening_policy(IGetVisits& get_visits, IGetChildren& get_children, IAddChild& add_child, IMixNumber& mix_number,
                    IPolicyChoose& policy, double widening_constant, double widening_exponent);
    size_t policy_choose(const uint64_t& node, const choice_options& get_choice_count,
                         const choice_options& get_choice_at);
private:
    size_t draw_option(uint64_t node, const choice_options& options, const std::vector<size_t>& open) const;
    static bool is_open_to(const choice_options& options, const std::vector<size_t>& open, size_t option);
    // How many numbers are mixed for an option not open yet before the options are counted out instead.
    static constexpr size_t k_attempts = 64;
    IGetVisits& get_visits_;
    IGetChildren& get_children_;
    IAddChild& add_child_;
    IMixNumber& mix_number_;
    IPolicyChoose& policy_;
    double widening_constant_;
    double widening_exponent_;
};

#define WIDENING_POLICY_TEMPLATE                                                                                     \
    template<typename IGetVisits, typename IGetChildren, typename IAddChild, typename IMixNumber,                   \
             typename IPolicyChoose>
#define WIDENING_POLICY widening_policy<IGetVisits, IGetChildren, IAddChild, IMixNumber, IPolicyChoose>

WIDENING_POLICY_TEMPLATE
WIDENING_POLICY::widening_policy(IGetVisits& get_visits, IGetChildren& get_children, IAddChild& add_child,
                                 IMixNumber& mix_number, IPolicyChoose& policy, double widening_constant,
                                 double widening_exponent)
    : get_visits_(get_visits)
    , get_children_(get_children)
    , add_child_(add_child)
    , mix_number_(mix_number)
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
    const double visits = static_cast<double>(get_visits_.get_visits(node));
    const double widened = widening_constant_ * std::pow(visits, widening_exponent_);
    const size_t allowed = std::min(valid, std::max<size_t>(1, static_cast<size_t>(widened)));
    while (get_children_.get_children(node).size() < allowed)
        add_child_.add_child(node, draw_option(node, options, get_children_.get_children(node)));
    const std::vector<size_t>& open = get_children_.get_children(node);
    return policy_.policy_choose(node, open, open);
}

// An option not open yet, drawn by mixed numbers, or, when they keep missing, counted out among the rest.
WIDENING_POLICY_TEMPLATE
size_t WIDENING_POLICY::draw_option(uint64_t node, const choice_options& options,
                                    const std::vector<size_t>& open) const {
    for (size_t attempt = 0; attempt < k_attempts; ++attempt) {
        const uint64_t salt = static_cast<uint64_t>(open.size() * k_attempts + attempt + 1);
        const size_t option = mix_number_.mix_number(node ^ mix_number_.mix_number(salt)) % options.count;
        if (is_open_to(options, open, option)) return option;
    }
    std::vector<size_t> rest;
    for (size_t option = 0; option < options.count; ++option)
        if (is_open_to(options, open, option)) rest.push_back(option);
    DEBUG_ASSERT(!rest.empty());
    return rest[mix_number_.mix_number(node ^ open.size()) % rest.size()];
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
