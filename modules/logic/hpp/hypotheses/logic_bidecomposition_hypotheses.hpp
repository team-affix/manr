#ifndef LOGIC_BIDECOMPOSITION_HYPOTHESES_HPP
#define LOGIC_BIDECOMPOSITION_HYPOTHESES_HPP

#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/logic_symbols.hpp"
#include "value_objects/logic_truth_table.hpp"
#include "value_objects/pw_data_point.hpp"

constexpr size_t k_logic_default_max_decompositions = 4000;
constexpr size_t k_logic_default_max_shared_inputs = 2;

// A detector that reads a truth table as a composition of any depth, by bi-decomposition: f = c(g(A), h(B)) for a
// connective c (`or`, `and`, `xor`) and two functions of disjoint groups of inputs A and B, each decomposed again in
// turn, down to leaves the leaf domain fits (primitives, parities, covers). Depth is bounded only by the inputs: each
// level splits them.
//
// For a split of the inputs f depends on, each test is one pass over the table, and the unseen rows stay don't cares:
//   or    g(a) is 1 where every known f(a, .) is 1, h(b) likewise; every known 1 must be g(a) or h(b);
//   and   the same with 0s;
//   xor   g(a) xor h(b) = f(a, b) on every known row, solved by propagating parities over the rows (a refutation
//         when a cycle disagrees); a group of unconstrained values is set to 0.
// Every split of the support into two groups is tried (one table pass each) and the smallest composition, or the
// smallest leaf, is kept; results are memoized per table. `max_decompositions` bounds the work on wide tables.
//
// The two parts may also share inputs: f = c(g(A, C), h(B, C)) for a set C of at most `max_shared_inputs` inputs
// both read (`xor(maj(a, b, c), and(a, d))` shares a). The tests are the same with each part's projection taken over
// its own inputs and C, which checks them for each assignment of C; each part still loses inputs (A and B are not
// empty), so the depth stays bounded by the inputs.
//
// Two more outer shapes are read on an input v (or two, x and y), each on strictly less of the table:
//   mux   mux(v, g, h): g is f where v holds and h is f where it fails, each made independent of v (Shannon's
//         expansion; it always applies, and is kept when it is smaller);
//   maj   maj(x, y, g) for inputs x and y, plain or negated: where they agree, f must equal them, and where they
//         differ, g is f.
// The selector of a mux may itself be a function s of a group S of inputs (`mux(xor(a, b), c, d)`): f restricted to
// each assignment of S is a function of the other inputs, and when these restrictions fall into two classes
// (compatible on the rows both know), s says which, and the two classes are the branches (Ashenhurst's decomposition
// with one intermediate). Each group of at least two inputs, not all of the support, is one table pass; s, and the
// branches, are decomposed in turn, with s in both polarities.
template<typename IProposeLeaves, typename IFindTable, typename IEvaluateConditionAt, typename IMeasureCost,
         typename IMakeLiteral, typename IMakePoint, typename IMakeFunctor>
struct logic_bidecomposition_hypotheses {
    logic_bidecomposition_hypotheses(IProposeLeaves& propose_leaves,
                                     IFindTable& find_table,
                                     IEvaluateConditionAt& evaluate_condition_at,
                                     IMeasureCost& measure_cost,
                                     IMakeLiteral& make_literal,
                                     IMakePoint& make_point,
                                     IMakeFunctor& make_functor,
                                     logic_symbols symbols,
                                     std::vector<uint32_t> variables,
                                     size_t max_decompositions = k_logic_default_max_decompositions,
                                     size_t max_shared_inputs = k_logic_default_max_shared_inputs);
    void propose_hypotheses(const std::vector<pw_data_point>& points, std::vector<const expr*>& out);
private:
    using parts_t = std::pair<logic_truth_table, logic_truth_table>;
    struct selected {
        logic_truth_table select;
        logic_truth_table then;
        logic_truth_table otherwise;
        auto operator<=>(const selected&) const = default;
    };
    // a table whose best formula is smaller than this tries no mux or maj on it
    static constexpr size_t k_min_selected_cost = 5;
    // the bit that tags a right assignment as a node of the xor split's graph
    static constexpr uint64_t k_right_tag = uint64_t(1) << 63;
    // the classes a mux's selector tells apart
    static constexpr size_t k_selected_classes = 2;

    const expr* decompose(const logic_truth_table& table, bool top);
    const expr* find_decomposition(const logic_truth_table& table, bool top);
    const expr* decompose_on_input(const logic_truth_table& table, size_t position);
    const expr* find_leaf(const logic_truth_table& table);
    uint64_t find_support(const logic_truth_table& table) const;
    std::vector<uint64_t> make_subsets(uint64_t set) const;
    std::optional<parts_t> split_bounded(const logic_truth_table& table, uint64_t left_inputs, uint64_t right_inputs,
                                         bool value) const;
    std::optional<parts_t> split_exclusive(const logic_truth_table& table, uint64_t left_inputs,
                                           uint64_t right_inputs) const;
    logic_truth_table make_table(const std::map<uint64_t, bool>& values, uint64_t group) const;
    std::optional<logic_truth_table> make_cofactor(const logic_truth_table& table, size_t position, bool value) const;
    std::optional<selected> split_selected(const logic_truth_table& table, uint64_t selector_inputs) const;
    std::optional<logic_truth_table> make_majority_rest(const logic_truth_table& table, size_t first, bool first_plain,
                                                        size_t second, bool second_plain) const;
    const expr* render_literal(size_t position, bool plain);
    std::vector<pw_data_point> make_points(const logic_truth_table& table);

    IProposeLeaves& propose_leaves_;
    IFindTable& find_table_;
    IEvaluateConditionAt& evaluate_condition_at_;
    IMeasureCost& measure_cost_;
    IMakeLiteral& make_literal_;
    IMakePoint& make_point_;
    IMakeFunctor& make_functor_;
    logic_symbols symbols_;
    std::vector<uint32_t> variables_;
    size_t width_;
    size_t max_decompositions_;
    size_t max_shared_inputs_;
    size_t decompositions_;
    std::map<logic_truth_table, const expr*> decomposed_;
};

#define LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE                                                         \
    template<typename IProposeLeaves, typename IFindTable, typename IEvaluateConditionAt, typename IMeasureCost, \
             typename IMakeLiteral, typename IMakePoint, typename IMakeFunctor>
#define LOGIC_BIDECOMPOSITION_HYPOTHESES                                                                    \
    logic_bidecomposition_hypotheses<IProposeLeaves, IFindTable, IEvaluateConditionAt, IMeasureCost, IMakeLiteral, \
                                     IMakePoint, IMakeFunctor>

LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE LOGIC_BIDECOMPOSITION_HYPOTHESES::logic_bidecomposition_hypotheses(
    IProposeLeaves& propose_leaves,
    IFindTable& find_table,
    IEvaluateConditionAt& evaluate_condition_at,
    IMeasureCost& measure_cost,
    IMakeLiteral& make_literal,
    IMakePoint& make_point,
    IMakeFunctor& make_functor,
    logic_symbols symbols,
    std::vector<uint32_t> variables,
    size_t max_decompositions,
    size_t max_shared_inputs)
    : propose_leaves_(propose_leaves)
    , find_table_(find_table)
    , evaluate_condition_at_(evaluate_condition_at)
    , measure_cost_(measure_cost)
    , make_literal_(make_literal)
    , make_point_(make_point)
    , make_functor_(make_functor)
    , symbols_(symbols)
    , variables_(std::move(variables))
    , width_(variables_.size())
    , max_decompositions_(max_decompositions)
    , max_shared_inputs_(max_shared_inputs)
    , decompositions_(0)
    , decomposed_() {}

LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE void LOGIC_BIDECOMPOSITION_HYPOTHESES::propose_hypotheses(
    const std::vector<pw_data_point>& points, std::vector<const expr*>& out) {
    const std::optional<logic_truth_table> table = find_table_.find_table(points);
    if (!table.has_value() || table.value().rows.empty())
        return;
    decompositions_ = 0;
    const expr* composition = decompose(table.value(), true);
    if (composition == nullptr)
        return;
    out.push_back(composition);
}

// The smallest formula found for the table, memoized.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE const expr* LOGIC_BIDECOMPOSITION_HYPOTHESES::decompose(
    const logic_truth_table& table, bool top) {
    const auto known = decomposed_.find(table);
    if (known != decomposed_.end())
        return known->second;
    const expr* best = find_decomposition(table, top);
    decomposed_.emplace(table, best);
    return best;
}

// The smallest formula found for the table: a leaf, or a connective of two decomposed parts.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE const expr* LOGIC_BIDECOMPOSITION_HYPOTHESES::find_decomposition(
    const logic_truth_table& table, bool top) {
    ++decompositions_;
    const expr* best = find_leaf(table);
    size_t best_cost = best == nullptr ? SIZE_MAX : measure_cost_.measure_cost(best);
    const uint64_t support = find_support(table);
    const uint64_t all = (uint64_t(1) << width_) - 1;
    const bool splittable = std::popcount(support) >= 2 && decompositions_ < max_decompositions_;
    if (!splittable)
        return best;
    const std::vector<uint64_t> subsets = make_subsets(support);
    bool composed = false;
    // every shared set C of at most `max_shared_inputs` support inputs, and every split of the rest into A (holding
    // the rest's lowest input) and B, both not empty: g reads A and C, h everything but A
    for (const uint64_t shared : subsets) {
        const bool few_shared = static_cast<size_t>(std::popcount(shared)) <= max_shared_inputs_;
        if (!few_shared)
            continue;
        const uint64_t rest = support & ~shared;
        const bool splits = std::popcount(rest) >= 2;
        if (!splits)
            continue;
        const uint64_t lowest = rest & (~rest + 1);
        for (uint64_t group = rest; group != 0; group = (group - 1) & rest) {
            const bool proper = (group & lowest) != 0 && group != rest;
            if (!proper)
                continue;
            const uint64_t left_inputs = group | shared;
            const uint64_t right_inputs = all & ~group;
            for (const uint32_t combiner : {symbols_.disjunction, symbols_.conjunction, symbols_.exclusion}) {
                const std::optional<parts_t> parts =
                    combiner == symbols_.exclusion
                        ? split_exclusive(table, left_inputs, right_inputs)
                        : split_bounded(table, left_inputs, right_inputs, combiner == symbols_.disjunction);
                if (!parts.has_value())
                    continue;
                const expr* left = decompose(parts.value().first, false);
                const expr* right = decompose(parts.value().second, false);
                if (left == nullptr || right == nullptr)
                    continue;
                const expr* composition = make_functor_.make_functor(combiner, {left, right});
                composed = true;
                const size_t cost = measure_cost_.measure_cost(composition);
                if (cost >= best_cost)
                    continue;
                best = composition;
                best_cost = cost;
            }
        }
    }
    // mux on one input, maj with two inputs: at the top, and below it where no split by a connective was found (a mux
    // always applies, so trying it everywhere would explore every restriction of the table), while nothing smaller
    // than `k_min_selected_cost` is found
    const bool selectable = (top || !composed) && best_cost >= k_min_selected_cost;
    if (!selectable)
        return best;
    for (size_t position = 0; position < width_; ++position) {
        const bool supported = (support >> position & 1) != 0;
        if (!supported)
            continue;
        const expr* multiplexed = decompose_on_input(table, position);
        const size_t multiplexed_cost = multiplexed == nullptr ? SIZE_MAX : measure_cost_.measure_cost(multiplexed);
        if (multiplexed_cost < best_cost) {
            best = multiplexed;
            best_cost = multiplexed_cost;
        }
        for (size_t other = position + 1; other < width_; ++other) {
            const bool other_supported = (support >> other & 1) != 0;
            if (!other_supported)
                continue;
            for (const bool first_plain : {true, false})
                for (const bool second_plain : {true, false}) {
                    const std::optional<logic_truth_table> rest =
                        make_majority_rest(table, position, first_plain, other, second_plain);
                    if (!rest.has_value())
                        continue;
                    const expr* third = decompose(rest.value(), false);
                    if (third == nullptr)
                        continue;
                    const expr* composition = make_functor_.make_functor(
                        symbols_.majority,
                        {render_literal(position, first_plain), render_literal(other, second_plain), third});
                    const size_t cost = measure_cost_.measure_cost(composition);
                    if (cost >= best_cost)
                        continue;
                    best = composition;
                    best_cost = cost;
                }
        }
    }
    for (const uint64_t selector : subsets) {
        const bool proper = std::popcount(selector) >= 2 && selector != support;
        if (!proper)
            continue;
        const std::optional<selected> parts = split_selected(table, selector);
        if (!parts.has_value())
            continue;
        logic_truth_table flipped{.width = width_, .rows = {}};
        for (const auto& [row, output] : parts.value().select.rows)
            flipped.rows.emplace(row, !output);
        for (const bool plain : {true, false}) {
            const expr* select = decompose(plain ? parts.value().select : flipped, false);
            const expr* then = decompose(plain ? parts.value().then : parts.value().otherwise, false);
            const expr* otherwise = decompose(plain ? parts.value().otherwise : parts.value().then, false);
            if (select == nullptr || then == nullptr || otherwise == nullptr)
                continue;
            const expr* composition = make_functor_.make_functor(symbols_.multiplexer, {select, then, otherwise});
            const size_t cost = measure_cost_.measure_cost(composition);
            if (cost >= best_cost)
                continue;
            best = composition;
            best_cost = cost;
        }
    }
    return best;
}

// mux(v, g, h) for the input v at `position`, g and h decomposed; nullptr when either cofactor is unknown or has no
// formula.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE const expr* LOGIC_BIDECOMPOSITION_HYPOTHESES::decompose_on_input(
    const logic_truth_table& table, size_t position) {
    const std::optional<logic_truth_table> then = make_cofactor(table, position, true);
    const std::optional<logic_truth_table> otherwise = make_cofactor(table, position, false);
    if (!then.has_value() || !otherwise.has_value())
        return nullptr;
    const expr* left = decompose(then.value(), false);
    const expr* right = decompose(otherwise.value(), false);
    if (left == nullptr || right == nullptr)
        return nullptr;
    const expr* select = make_functor_.make_functor(variables_[position], {});
    return make_functor_.make_functor(symbols_.multiplexer, {select, left, right});
}

// The smallest leaf fit that reproduces every known row; a constant table is its literal.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE const expr* LOGIC_BIDECOMPOSITION_HYPOTHESES::find_leaf(
    const logic_truth_table& table) {
    bool seen_true = false;
    bool seen_false = false;
    for (const auto& [row, output] : table.rows) {
        seen_true = seen_true || output;
        seen_false = seen_false || !output;
    }
    if (!seen_true || !seen_false)
        return make_literal_.make_literal(integer(seen_true ? 1 : 0));
    const std::vector<pw_data_point> points = make_points(table);
    std::vector<const expr*> leaves;
    propose_leaves_.propose_hypotheses(points, leaves);
    const expr* best = nullptr;
    size_t best_cost = SIZE_MAX;
    for (const expr* leaf : leaves) {
        const size_t cost = measure_cost_.measure_cost(leaf);
        if (cost >= best_cost)
            continue;
        bool exact = true;
        size_t index = 0;
        for (const auto& [row, output] : table.rows) {
            const std::optional<bool> truth = evaluate_condition_at_.evaluate_condition_at(leaf, points[index].input);
            exact = exact && truth.has_value() && truth.value() == output;
            ++index;
            if (!exact)
                break;
        }
        if (!exact)
            continue;
        best = leaf;
        best_cost = cost;
    }
    return best;
}

// The inputs the table depends on: those where two known rows differing in that input alone differ in output.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE uint64_t LOGIC_BIDECOMPOSITION_HYPOTHESES::find_support(
    const logic_truth_table& table) const {
    uint64_t support = 0;
    for (const auto& [row, output] : table.rows)
        for (size_t position = 0; position < width_; ++position) {
            const auto neighbour = table.rows.find(row ^ (uint64_t(1) << position));
            const bool differs = neighbour != table.rows.end() && neighbour->second != output;
            if (!differs)
                continue;
            support |= uint64_t(1) << position;
        }
    return support;
}

// Every subset of the set, from the set itself down to the empty set, in decreasing order.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::vector<uint64_t> LOGIC_BIDECOMPOSITION_HYPOTHESES::make_subsets(
    uint64_t set) const {
    std::vector<uint64_t> subsets{set};
    while (subsets.back() != 0)
        subsets.push_back((subsets.back() - 1) & set);
    return subsets;
}

// An `or` (value 1) or `and` (value 0) split: g and h take `value` on an assignment of their inputs where every known
// row with that assignment has it.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::optional<typename LOGIC_BIDECOMPOSITION_HYPOTHESES::parts_t>
LOGIC_BIDECOMPOSITION_HYPOTHESES::split_bounded(const logic_truth_table& table, uint64_t left_inputs,
                                                uint64_t right_inputs, bool value) const {
    std::map<uint64_t, bool> left;
    std::map<uint64_t, bool> right;
    for (const auto& [row, output] : table.rows) {
        const bool agrees = output == value;
        const auto first = left.emplace(row & left_inputs, agrees).first;
        first->second = first->second && agrees;
        const auto second = right.emplace(row & right_inputs, agrees).first;
        second->second = second->second && agrees;
    }
    // every known row of the bounding value must be covered by one side
    for (const auto& [row, output] : table.rows) {
        if (output != value)
            continue;
        const bool covered = left.at(row & left_inputs) || right.at(row & right_inputs);
        if (!covered)
            return std::nullopt;
    }
    // as functions: the side's value where it is bounded, the other value elsewhere
    std::map<uint64_t, bool> left_values;
    std::map<uint64_t, bool> right_values;
    for (const auto& [part, bounded] : left)
        left_values.emplace(part, bounded ? value : !value);
    for (const auto& [part, bounded] : right)
        right_values.emplace(part, bounded ? value : !value);
    return parts_t{make_table(left_values, left_inputs), make_table(right_values, right_inputs)};
}

// An `xor` split: g xor h = f on every known row, by parity propagation over a graph whose nodes are the two sides'
// input assignments and whose edges are the known rows.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::optional<typename LOGIC_BIDECOMPOSITION_HYPOTHESES::parts_t>
LOGIC_BIDECOMPOSITION_HYPOTHESES::split_exclusive(const logic_truth_table& table, uint64_t left_inputs,
                                                  uint64_t right_inputs) const {
    // nodes: a left assignment as itself, a right assignment tagged by the top bit
    std::map<uint64_t, std::vector<std::pair<uint64_t, bool>>> edges;
    for (const auto& [row, output] : table.rows) {
        const uint64_t left_node = row & left_inputs;
        const uint64_t right_node = (row & right_inputs) | k_right_tag;
        edges[left_node].emplace_back(right_node, output);
        edges[right_node].emplace_back(left_node, output);
    }
    std::map<uint64_t, bool> values;
    for (const auto& [start, unused] : edges) {
        if (values.contains(start))
            continue;
        values.emplace(start, false);
        std::vector<uint64_t> pending{start};
        while (!pending.empty()) {
            const uint64_t node = pending.back();
            pending.pop_back();
            for (const auto& [next, parity] : edges.at(node)) {
                const bool wanted = values.at(node) != parity;
                const auto known = values.find(next);
                if (known != values.end()) {
                    if (known->second != wanted)
                        return std::nullopt;
                    continue;
                }
                values.emplace(next, wanted);
                pending.push_back(next);
            }
        }
    }
    std::map<uint64_t, bool> left_values;
    std::map<uint64_t, bool> right_values;
    for (const auto& [node, value] : values) {
        const bool right_node = (node & k_right_tag) != 0;
        (right_node ? right_values : left_values).emplace(node & ~k_right_tag, value);
    }
    return parts_t{make_table(left_values, left_inputs), make_table(right_values, right_inputs)};
}

// A function of one group as a full table: every row whose group bits have a value gets it.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE logic_truth_table LOGIC_BIDECOMPOSITION_HYPOTHESES::make_table(
    const std::map<uint64_t, bool>& values, uint64_t group) const {
    logic_truth_table table{.width = width_, .rows = {}};
    for (uint64_t row = 0; row < (uint64_t(1) << width_); ++row) {
        const auto value = values.find(row & group);
        if (value == values.end())
            continue;
        table.rows.emplace(row, value->second);
    }
    return table;
}

// f where the input at `position` has `value`, as a table independent of that input; nothing when no known row has it.
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::optional<logic_truth_table>
LOGIC_BIDECOMPOSITION_HYPOTHESES::make_cofactor(const logic_truth_table& table, size_t position, bool value) const {
    const uint64_t bit = uint64_t(1) << position;
    logic_truth_table cofactor{.width = width_, .rows = {}};
    for (const auto& [row, output] : table.rows) {
        const bool matches = ((row & bit) != 0) == value;
        if (!matches)
            continue;
        cofactor.rows.emplace(row & ~bit, output);
        cofactor.rows.emplace(row | bit, output);
    }
    if (cofactor.rows.empty())
        return std::nullopt;
    return cofactor;
}

// For mux(s(S), g, h): the restrictions of f to each assignment of S, put greedily into at most two classes of
// compatible functions of the other inputs; s is 1 on the assignments of the first class. Nothing when they need more
// classes, or one class does (f does not depend on S).
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::optional<typename LOGIC_BIDECOMPOSITION_HYPOTHESES::selected>
LOGIC_BIDECOMPOSITION_HYPOTHESES::split_selected(const logic_truth_table& table, uint64_t selector_inputs) const {
    const uint64_t others = ((uint64_t(1) << width_) - 1) & ~selector_inputs;
    std::map<uint64_t, std::map<uint64_t, bool>> restrictions;
    for (const auto& [row, output] : table.rows)
        restrictions[row & selector_inputs].emplace(row & others, output);
    std::vector<std::map<uint64_t, bool>> classes;
    std::map<uint64_t, bool> select;
    for (const auto& [assignment, restriction] : restrictions) {
        size_t chosen = classes.size();
        for (size_t index = 0; index < classes.size() && chosen == classes.size(); ++index) {
            bool compatible = true;
            for (const auto& [rest, output] : restriction) {
                const auto known = classes[index].find(rest);
                compatible = compatible && (known == classes[index].end() || known->second == output);
            }
            if (compatible)
                chosen = index;
        }
        if (chosen == k_selected_classes)
            return std::nullopt;
        if (chosen == classes.size())
            classes.emplace_back();
        classes[chosen].insert(restriction.begin(), restriction.end());
        select.emplace(assignment, chosen == 0);
    }
    if (classes.size() < k_selected_classes)
        return std::nullopt;
    return selected{.select = make_table(select, selector_inputs),
                    .then = make_table(classes[0], others),
                    .otherwise = make_table(classes[1], others)};
}

// For maj(x, y, g): where the two literals agree, f must equal them; g is f on the rows where they differ. Nothing
// when a row where they agree contradicts that, or no row has them agree (g would be all of f).
LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::optional<logic_truth_table>
LOGIC_BIDECOMPOSITION_HYPOTHESES::make_majority_rest(const logic_truth_table& table, size_t first, bool first_plain,
                                                     size_t second, bool second_plain) const {
    logic_truth_table rest{.width = width_, .rows = {}};
    bool agreed = false;
    for (const auto& [row, output] : table.rows) {
        const bool first_literal = ((row >> first & 1) != 0) == first_plain;
        const bool second_literal = ((row >> second & 1) != 0) == second_plain;
        if (first_literal == second_literal) {
            if (output != first_literal)
                return std::nullopt;
            agreed = true;
            continue;
        }
        rest.rows.emplace(row, output);
    }
    if (!agreed || rest.rows.empty())
        return std::nullopt;
    return rest;
}

LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE const expr* LOGIC_BIDECOMPOSITION_HYPOTHESES::render_literal(
    size_t position, bool plain) {
    const expr* variable = make_functor_.make_functor(variables_[position], {});
    return plain ? variable : make_functor_.make_functor(symbols_.negation, {variable});
}

LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE std::vector<pw_data_point> LOGIC_BIDECOMPOSITION_HYPOTHESES::make_points(
    const logic_truth_table& table) {
    std::vector<pw_data_point> points;
    points.reserve(table.rows.size());
    for (const auto& [row, output] : table.rows) {
        const expr* input = make_point_.make_point(row, width_);
        points.push_back(pw_data_point{.input = input, .output = make_literal_.make_literal(integer(output ? 1 : 0))});
    }
    return points;
}

#undef LOGIC_BIDECOMPOSITION_HYPOTHESES
#undef LOGIC_BIDECOMPOSITION_HYPOTHESES_TEMPLATE

#endif
