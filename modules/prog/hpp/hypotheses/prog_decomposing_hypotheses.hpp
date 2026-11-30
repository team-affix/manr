#ifndef PROG_DECOMPOSING_HYPOTHESES_HPP
#define PROG_DECOMPOSING_HYPOTHESES_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_hole.hpp"
#include "value_objects/prog_spec.hpp"
#include "value_objects/prog_symbols.hpp"
#include "value_objects/pw_data_point.hpp"

constexpr size_t k_prog_default_max_depth = 4;
constexpr size_t k_prog_default_top_terms = 250000;
constexpr size_t k_prog_default_sub_terms = 15000;
constexpr size_t k_prog_default_hole_size = 8;
constexpr size_t k_prog_default_max_solves = 32;
constexpr size_t k_prog_default_min_decomposed_points = 3;
constexpr size_t k_prog_default_max_decomposed_searches = 3;
constexpr size_t k_prog_split_size = 5;
constexpr uint32_t k_prog_hole_marker = 1u << 29;
constexpr size_t k_prog_unbounded = 1u << 20;

// Hypothesis source: programs found by decomposing the data top-down, so a program of many steps is found as many
// small searches (`docs/prog.md`, composition). A specification (`prog_spec`: environments, outputs, a relation; at
// the top, the data set's, from `build_spec`) is solved by the enumerator (`find_program`) when small, else split by
// the step its outputs show:
//
// - a step whose input the outputs determine (its inverse is computed from the data, and the rest is a new
//   specification, solved recursively): `reverse` (the outputs reversed); `sort` and `sort(unique(..))` (sorted
//   outputs: any permutation of them, or the same set, under the relation); `map(f, L)` over an input L as long as
//   each output (f's specification: each element to its image); `filter(p, L)` over a source L holding each output as
//   a subsequence (an input, or the smallest program that does; p's specification: each element to whether it is
//   kept); `append(A, B)` split at an input's length (A's and B's specifications: the parts); a tree map, a tree of the
//   input's shape (`tfold(lams(3, node(#2, f, #0)), leaf, T)`, f's specification: each value to its image);
// - a step whose input they do not determine, as a frame with a hole the enumerator fills, checked through the frame
//   (`fill_hole`): a count `length(filter(lam(□), L))`, a sum `fold(lam(lam(#1 + □)), 0, L)`, a tree sum;
// - a helper: an output that combines one function of two inputs, `let(lam(g), c(app(#0, a), app(#0, b)))` for c
//   an arithmetic operation or `append`, the helper g a hole (or a sum or count of one) filled once for both uses, so
//   it is searched at its own size, not twice its size.
//
// The enumerator searches each specification first (`top_terms` terms at the top, `sub_terms` below), and a
// specification it solves in at most `k_prog_split_size` nodes is not split (no split is smaller). Each split
// recurses, up to `max_depth` steps, so the depth of a program is not bounded by the enumerator's size; at most
// `max_solves` searches are made per data set (a hole's content has at most `hole_size` nodes). Helpers are tried
// first at the top, a reverse last (it applies to any list). Every result is checked on every sample, and the
// smallest wins. It needs `min_decomposed_points` samples. Memoized per data set, at most `max_decomposed_searches`
// sets.
template<typename IFindProgram, typename IFillHole, typename IInterpret, typename IMatchRelation,
         typename IFindLiteralValue, typename IMakeLiteral, typename IMakeIndex, typename IMakeFunctor,
         typename IMakeVar, typename IFindElements, typename IMakeList, typename IMakeLambda, typename IMeasureCost,
         typename IBuildSpec>
struct prog_decomposing_hypotheses {
    prog_decomposing_hypotheses(IFindProgram& find_program,
                                IFillHole& fill_hole,
                                IInterpret& interpret,
                                IMatchRelation& match_relation,
                                IFindLiteralValue& find_literal_value,
                                IMakeLiteral& make_literal,
                                IMakeIndex& make_index,
                                IMakeFunctor& make_functor,
                                IMakeVar& make_var,
                                IFindElements& find_elements,
                                IMakeList& make_list,
                                IMakeLambda& make_lambda,
                                IMeasureCost& measure_cost,
                                IBuildSpec& build_spec,
                                prog_symbols symbols,
                                size_t max_depth = k_prog_default_max_depth,
                                size_t top_terms = k_prog_default_top_terms,
                                size_t sub_terms = k_prog_default_sub_terms,
                                size_t hole_size = k_prog_default_hole_size,
                                size_t max_solves = k_prog_default_max_solves,
                                size_t min_decomposed_points = k_prog_default_min_decomposed_points,
                                size_t max_decomposed_searches = k_prog_default_max_decomposed_searches);
    void propose_hypotheses(const std::vector<pw_data_point>& points, std::vector<const expr*>& out);
private:
    using values_t = std::vector<const expr*>;

    // the nodes a step adds around its parts (a part has at least one): `sort(P)`; `sort(unique(P))`; `reverse(P)`;
    // `map(lam(f), L)` around f; `filter(lam(p), S)` around p and S; `append(A, B)` around A and B;
    // `map(lam(f), filter(lam(p), L))` around f and p; `tfold(lams(3, node(#2, f, #0)), leaf, T)` around f
    static constexpr size_t k_sort_overhead = 1;
    static constexpr size_t k_sorted_set_overhead = 2;
    static constexpr size_t k_reverse_overhead = 1;
    static constexpr size_t k_map_overhead = 3;
    static constexpr size_t k_filter_overhead = 2;
    static constexpr size_t k_append_overhead = 1;
    static constexpr size_t k_filtered_map_overhead = 5;
    static constexpr size_t k_tree_map_overhead = 8;
    // a helper's search takes this share of the top's terms
    static constexpr size_t k_helper_terms_share = 4;
    // placeholders vary over (index * stride) % modulus - offset; a node's right one is shifted from its left one
    static constexpr size_t k_placeholder_stride = 7;
    static constexpr size_t k_placeholder_modulus = 13;
    static constexpr size_t k_placeholder_offset = 6;
    static constexpr size_t k_right_placeholder_shift = 5;

    std::optional<const expr*> solve(const prog_spec& spec, size_t depth, size_t bound);
    size_t find_room(const std::optional<const expr*>& best, size_t overhead);
    void split_list(const prog_spec& spec, size_t depth, std::optional<const expr*>& best);
    void split_map(const prog_spec& spec, size_t depth, size_t position, const std::vector<values_t>& inputs,
                   const std::vector<values_t>& outputs, std::optional<const expr*>& best);
    void split_append(const prog_spec& spec, size_t depth, const std::vector<values_t>& inputs,
                      const std::vector<values_t>& outputs, std::optional<const expr*>& best);
    void split_computed_filter(const prog_spec& spec, size_t depth, const std::vector<values_t>& outputs,
                               bool filtered, std::optional<const expr*>& best);
    void split_reverse(const prog_spec& spec, size_t depth, const std::vector<values_t>& outputs,
                       std::optional<const expr*>& best);
    void split_tree(const prog_spec& spec, size_t depth, std::optional<const expr*>& best);
    void fill_aggregates(const prog_spec& spec, std::optional<const expr*>& best);
    void fill_list_aggregates(const prog_spec& spec, const expr* input, const std::vector<values_t>& inputs,
                              const expr* hole, const expr* zero, std::optional<const expr*>& best);
    void fill_unordered(const prog_spec& spec, std::optional<const expr*>& best);
    void fill_listed_tree(const prog_spec& spec, size_t position, const expr* input, const expr* hole,
                          const expr* exemplar, const expr* nil, std::optional<const expr*>& best);
    void fill_helpers(const prog_spec& spec, std::optional<const expr*>& best);
    void collect_list_forms(const values_t& arguments, const expr* hole, const expr* zero, const expr* input,
                            std::vector<std::pair<const expr*, std::vector<values_t>>>& forms);
    void collect_tree_form(const values_t& arguments, const expr* hole, const expr* zero, const expr* input,
                           std::vector<std::pair<const expr*, std::vector<values_t>>>& forms);
    void filter_from(const prog_spec& spec, size_t depth, const expr* source, std::optional<const expr*>& best);
    void filter_before_map(const prog_spec& spec, size_t depth, const expr* body, size_t position,
                           std::optional<const expr*>& best);
    void try_improve(const expr* candidate, const prog_spec& spec, std::optional<const expr*>& best);
    void try_fill(const prog_hole& hole, const prog_spec& spec, std::optional<const expr*>& best);
    std::optional<std::vector<values_t>> find_column_lists(const prog_spec& spec, size_t position) const;
    bool is_tree(const expr* value) const;
    bool same_shape(const expr* left, const expr* right) const;
    void collect_nodes(const expr* in, const expr* out, const values_t& env, prog_spec& body) const;
    void collect_values(const expr* tree, values_t& values) const;
    const expr* make_placeholder(size_t index);
    const expr* make_input(const prog_spec& spec, size_t position);

    IFindProgram& find_program_;
    IFillHole& fill_hole_;
    IInterpret& interpret_;
    IMatchRelation& match_relation_;
    IFindLiteralValue& find_literal_value_;
    IMakeLiteral& make_literal_;
    IMakeIndex& make_index_;
    IMakeFunctor& make_functor_;
    IMakeVar& make_var_;
    IFindElements& find_elements_;
    IMakeList& make_list_;
    IMakeLambda& make_lambda_;
    IMeasureCost& measure_cost_;
    IBuildSpec& build_spec_;
    prog_symbols symbols_;
    size_t max_depth_;
    size_t top_terms_;
    size_t sub_terms_;
    size_t hole_size_;
    size_t max_solves_;
    size_t min_decomposed_points_;
    size_t max_decomposed_searches_;
    size_t solves_;
    std::map<prog_spec, std::pair<std::optional<const expr*>, size_t>> solved_;
    std::map<std::vector<const expr*>, std::optional<const expr*>> memo_;
};

#define PROG_DECOMPOSING_HYPOTHESES_TEMPLATE                                                                    \
    template<typename IFindProgram, typename IFillHole, typename IInterpret, typename IMatchRelation,        \
             typename IFindLiteralValue, typename IMakeLiteral, typename IMakeIndex, typename IMakeFunctor,   \
             typename IMakeVar, typename IFindElements, typename IMakeList, typename IMakeLambda,             \
             typename IMeasureCost, typename IBuildSpec>
#define PROG_DECOMPOSING_HYPOTHESES                                                                             \
    prog_decomposing_hypotheses<IFindProgram, IFillHole, IInterpret, IMatchRelation, IFindLiteralValue,       \
                                IMakeLiteral, IMakeIndex, IMakeFunctor, IMakeVar, IFindElements, IMakeList,   \
                                IMakeLambda, IMeasureCost, IBuildSpec>

PROG_DECOMPOSING_HYPOTHESES_TEMPLATE PROG_DECOMPOSING_HYPOTHESES::prog_decomposing_hypotheses(
    IFindProgram& find_program,
    IFillHole& fill_hole,
    IInterpret& interpret,
    IMatchRelation& match_relation,
    IFindLiteralValue& find_literal_value,
    IMakeLiteral& make_literal,
    IMakeIndex& make_index,
    IMakeFunctor& make_functor,
    IMakeVar& make_var,
    IFindElements& find_elements,
    IMakeList& make_list,
    IMakeLambda& make_lambda,
    IMeasureCost& measure_cost,
    IBuildSpec& build_spec,
    prog_symbols symbols,
    size_t max_depth,
    size_t top_terms,
    size_t sub_terms,
    size_t hole_size,
    size_t max_solves,
    size_t min_decomposed_points,
    size_t max_decomposed_searches)
    : find_program_(find_program)
    , fill_hole_(fill_hole)
    , interpret_(interpret)
    , match_relation_(match_relation)
    , find_literal_value_(find_literal_value)
    , make_literal_(make_literal)
    , make_index_(make_index)
    , make_functor_(make_functor)
    , make_var_(make_var)
    , find_elements_(find_elements)
    , make_list_(make_list)
    , make_lambda_(make_lambda)
    , measure_cost_(measure_cost)
    , build_spec_(build_spec)
    , symbols_(symbols)
    , max_depth_(max_depth)
    , top_terms_(top_terms)
    , sub_terms_(sub_terms)
    , hole_size_(hole_size)
    , max_solves_(max_solves)
    , min_decomposed_points_(min_decomposed_points)
    , max_decomposed_searches_(max_decomposed_searches)
    , solves_(0)
    , solved_()
    , memo_() {}

PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::propose_hypotheses(
    const std::vector<pw_data_point>& points, std::vector<const expr*>& out) {
    std::vector<const expr*> key;
    for (const pw_data_point& point : points) {
        key.push_back(point.input);
        key.push_back(point.output);
    }
    auto known = memo_.find(key);
    if (known == memo_.end() && memo_.size() >= max_decomposed_searches_)
        return;
    if (known == memo_.end()) {
        const prog_spec spec = build_spec_.build_spec(points);
        solves_ = 0;
        solved_.clear();
        const std::optional<const expr*> found =
            spec.envs.size() < min_decomposed_points_ ? std::nullopt : solve(spec, 0, k_prog_unbounded);
        known = memo_.emplace(key, found).first;
    }
    if (known->second.has_value())
        out.push_back(known->second.value());
}

// the smallest program found for the specification of at most `bound` nodes: the enumerator's, then every split, each
// searched only for programs smaller than the best so far
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE std::optional<const expr*> PROG_DECOMPOSING_HYPOTHESES::solve(
    const prog_spec& spec, size_t depth, size_t bound) {
    if (bound == 0)
        return std::nullopt;
    const auto known = solved_.find(spec);
    // known: a program (kept when within the bound), or none within a bound at least this one
    const bool settled = known != solved_.end()
                         && (known->second.first.has_value() || known->second.second >= bound);
    if (settled && known->second.first.has_value() && measure_cost_.measure_cost(known->second.first.value()) > bound)
        return std::nullopt;
    if (settled)
        return known->second.first;
    // a specification being solved is not solved again inside itself (a reverse of a reverse)
    solved_[spec] = {std::nullopt, k_prog_unbounded};
    std::optional<const expr*> best;
    if (solves_ < max_solves_) {
        ++solves_;
        const std::optional<const expr*> found =
            find_program_.find_program(spec, bound, depth == 0 ? top_terms_ : sub_terms_);
        if (found.has_value() && measure_cost_.measure_cost(found.value()) <= bound)
            try_improve(found.value(), spec, best);
    }
    const bool small = best.has_value() && measure_cost_.measure_cost(best.value()) <= k_prog_split_size;
    const bool deeper = depth < max_depth_ && solves_ < max_solves_ && !small;
    if (deeper && depth == 0)
        fill_helpers(spec, best);
    if (deeper) {
        split_list(spec, depth, best);
        split_tree(spec, depth, best);
        fill_aggregates(spec, best);
        fill_unordered(spec, best);
    }
    const bool within = best.has_value() && measure_cost_.measure_cost(best.value()) <= bound;
    solved_[spec] = {within ? best : std::nullopt, bound};
    return within ? best : std::nullopt;
}

// the nodes a part may have so that, with `overhead` nodes around it, the whole is smaller than the best so far
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE size_t PROG_DECOMPOSING_HYPOTHESES::find_room(
    const std::optional<const expr*>& best, size_t overhead) {
    const size_t limit = best.has_value() ? measure_cost_.measure_cost(best.value()) - 1 : k_prog_unbounded;
    return limit > overhead ? limit - overhead : 0;
}

// the splits of a specification whose outputs are lists: sorts, then per input a map, a filter and an append, then a
// filter over a computed source, and a reverse last
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::split_list(const prog_spec& spec, size_t depth,
                                                                                  std::optional<const expr*>& best) {
    if (spec.relation != k_prog_relation_equal)
        return;
    std::vector<values_t> outputs;
    bool long_enough = false;
    bool sorted = true;
    bool strict = true;
    for (const expr* output : spec.outputs) {
        const std::optional<values_t> elements = find_elements_.find_elements(output);
        if (!elements.has_value())
            return;
        outputs.push_back(elements.value());
        long_enough = long_enough || elements.value().size() >= 2;
        for (size_t position = 1; position < elements.value().size(); ++position) {
            const std::optional<integer> before = find_literal_value_.find_value(elements.value()[position - 1]);
            const std::optional<integer> after = find_literal_value_.find_value(elements.value()[position]);
            const bool ordered = before.has_value() && after.has_value() && before.value() <= after.value();
            sorted = sorted && ordered;
            strict = strict && ordered && before.value() < after.value();
        }
    }
    // sort(P), sort(unique(P)): P's outputs any permutation of the outputs, or any list of their elements
    if (long_enough && sorted) {
        const std::optional<const expr*> inner =
            solve(prog_spec{.envs = spec.envs, .outputs = spec.outputs, .relation = k_prog_relation_permutation},
                  depth + 1, find_room(best, k_sort_overhead));
        if (inner.has_value())
            try_improve(make_functor_.make_functor(symbols_.sort, {inner.value()}), spec, best);
    }
    if (long_enough && strict) {
        const std::optional<const expr*> inner =
            solve(prog_spec{.envs = spec.envs, .outputs = spec.outputs, .relation = k_prog_relation_set}, depth + 1,
                  find_room(best, k_sorted_set_overhead));
        if (inner.has_value())
            try_improve(make_functor_.make_functor(
                            symbols_.sort, {make_functor_.make_functor(symbols_.unique, {inner.value()})}),
                        spec, best);
    }
    const size_t positions = spec.envs.empty() ? 0 : spec.envs[0].size();
    bool filtered = false;
    for (size_t position = 0; position < positions; ++position) {
        const std::optional<std::vector<values_t>> inputs = find_column_lists(spec, position);
        if (!inputs.has_value())
            continue;
        split_map(spec, depth, position, inputs.value(), outputs, best);
        // filter(p, L): the input holds every output as a subsequence
        bool subsequence = true;
        for (size_t sample = 0; sample < spec.envs.size(); ++sample)
            subsequence = subsequence && match_relation_.match(k_prog_relation_supersequence,
                                                               spec.envs[sample][position], spec.outputs[sample]);
        if (subsequence) {
            filtered = true;
            filter_from(spec, depth, make_input(spec, position), best);
        }
        split_append(spec, depth, inputs.value(), outputs, best);
    }
    split_computed_filter(spec, depth, outputs, filtered, best);
    if (long_enough)
        split_reverse(spec, depth, outputs, best);
}

// map(f, L) over an input as long as each output: f's outputs are the outputs' elements, at the environment and L's
// element
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::split_map(
    const prog_spec& spec, size_t depth, size_t position, const std::vector<values_t>& inputs,
    const std::vector<values_t>& outputs, std::optional<const expr*>& best) {
    for (size_t sample = 0; sample < spec.envs.size(); ++sample)
        if (inputs[sample].size() != outputs[sample].size())
            return;
    prog_spec body{.envs = {}, .outputs = {}, .relation = k_prog_relation_equal};
    for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
        for (size_t element = 0; element < outputs[sample].size(); ++element) {
            values_t env = spec.envs[sample];
            env.push_back(inputs[sample][element]);
            body.envs.push_back(env);
            body.outputs.push_back(outputs[sample][element]);
        }
    }
    if (body.envs.empty())
        return;
    const std::optional<const expr*> inner = solve(body, depth + 1, find_room(best, k_map_overhead));
    if (!inner.has_value())
        return;
    try_improve(make_functor_.make_functor(
                    symbols_.map, {make_lambda_.make_lambda(1, inner.value()), make_input(spec, position)}),
                spec, best);
}

// append(A, B): the outputs split where an input's length says, the input's part first or last
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::split_append(
    const prog_spec& spec, size_t depth, const std::vector<values_t>& inputs, const std::vector<values_t>& outputs,
    std::optional<const expr*>& best) {
    for (size_t sample = 0; sample < spec.envs.size(); ++sample)
        if (inputs[sample].size() > outputs[sample].size())
            return;
    for (const bool prefix : {true, false}) {
        prog_spec first{.envs = spec.envs, .outputs = {}, .relation = k_prog_relation_equal};
        prog_spec second{.envs = spec.envs, .outputs = {}, .relation = k_prog_relation_equal};
        bool first_empty = true;
        bool second_empty = true;
        for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
            const values_t& output = outputs[sample];
            const size_t length = inputs[sample].size();
            const size_t cut = prefix ? length : output.size() - length;
            first.outputs.push_back(make_list_.make_list(values_t(output.begin(), output.begin() + cut)));
            second.outputs.push_back(make_list_.make_list(values_t(output.begin() + cut, output.end())));
            first_empty = first_empty && cut == 0;
            second_empty = second_empty && cut == output.size();
        }
        if (first_empty || second_empty)
            continue;
        const std::optional<const expr*> left = solve(first, depth + 1, find_room(best, k_append_overhead + 1));
        if (!left.has_value())
            continue;
        const std::optional<const expr*> right =
            solve(second, depth + 1, find_room(best, k_append_overhead + measure_cost_.measure_cost(left.value())));
        if (right.has_value())
            try_improve(make_functor_.make_functor(symbols_.append, {left.value(), right.value()}), spec, best);
    }
}

// filter(p, S) over a computed source holding every output as a subsequence, when no input is one: a map of an input
// (its function a hole; then also the filter before the map), else the smallest program that does
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::split_computed_filter(
    const prog_spec& spec, size_t depth, const std::vector<values_t>& outputs, bool filtered,
    std::optional<const expr*>& best) {
    std::optional<const expr*> element;
    for (const values_t& elements : outputs)
        if (!element.has_value() && !elements.empty())
            element = elements[0];
    const expr* hole = make_var_.make_var(k_prog_hole_marker);
    const expr* exemplar = !element.has_value() || find_literal_value_.find_value(element.value()).has_value()
                               ? make_literal_.make_literal(integer(0))
                               : make_functor_.make_functor(symbols_.nil, {});
    const prog_spec containing{.envs = spec.envs, .outputs = spec.outputs,
                               .relation = k_prog_relation_supersequence};
    // a mapped source's hole is typed by an output's element
    const size_t mapped_positions = !element.has_value() || spec.envs.empty() ? 0 : spec.envs[0].size();
    bool sourced = filtered;
    for (size_t position = 0; position < mapped_positions && !sourced; ++position) {
        const std::optional<std::vector<values_t>> inputs = find_column_lists(spec, position);
        if (!inputs.has_value() || solves_ >= max_solves_)
            continue;
        prog_hole mapped{.frames = {make_functor_.make_functor(
                             symbols_.map, {make_lambda_.make_lambda(1, hole), make_input(spec, position)})},
                         .marker = hole, .scope_envs = {}, .exemplar = exemplar, .spec = containing,
                         .max_size = hole_size_, .max_terms = sub_terms_};
        for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
            for (const expr* value : inputs.value()[sample]) {
                values_t env = spec.envs[sample];
                env.push_back(value);
                mapped.scope_envs.push_back(env);
            }
        }
        if (mapped.scope_envs.empty())
            continue;
        ++solves_;
        const std::optional<const expr*> source = fill_hole_.fill_hole(mapped);
        if (!source.has_value())
            continue;
        sourced = true;
        filter_from(spec, depth, source.value(), best);
        const expr* function = std::get<expr::functor>(source.value()->content).args[0];
        filter_before_map(spec, depth, std::get<expr::functor>(function->content).args[0], position, best);
    }
    if (sourced || solves_ >= max_solves_)
        return;
    ++solves_;
    const std::optional<const expr*> source =
        find_program_.find_program(containing, find_room(best, k_filter_overhead + 1), sub_terms_);
    if (source.has_value())
        filter_from(spec, depth, source.value(), best);
}

// reverse(P): P's outputs are the outputs reversed
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::split_reverse(
    const prog_spec& spec, size_t depth, const std::vector<values_t>& outputs, std::optional<const expr*>& best) {
    prog_spec reversed{.envs = spec.envs, .outputs = {}, .relation = k_prog_relation_equal};
    for (const values_t& elements : outputs)
        reversed.outputs.push_back(make_list_.make_list(values_t(elements.rbegin(), elements.rend())));
    const std::optional<const expr*> inner = solve(reversed, depth + 1, find_room(best, k_reverse_overhead));
    if (inner.has_value())
        try_improve(make_functor_.make_functor(symbols_.reverse, {inner.value()}), spec, best);
}

// filter(p, S): p's outputs say which of S's elements each output keeps (S's values hold the outputs in order)
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::filter_from(const prog_spec& spec, size_t depth,
                                                                                   const expr* source,
                                                                                   std::optional<const expr*>& best) {
    prog_spec predicate{.envs = {}, .outputs = {}, .relation = k_prog_relation_truth};
    bool dropped = false;
    for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
        const std::optional<const expr*> value = interpret_.interpret(source, spec.envs[sample], {});
        const std::optional<values_t> elements =
            value.has_value() ? find_elements_.find_elements(value.value()) : std::nullopt;
        const std::optional<values_t> wanted = find_elements_.find_elements(spec.outputs[sample]);
        if (!elements.has_value() || !wanted.has_value())
            return;
        size_t matched = 0;
        for (const expr* element : elements.value()) {
            const bool kept = matched < wanted.value().size() && wanted.value()[matched] == element;
            matched += kept ? 1 : 0;
            dropped = dropped || !kept;
            values_t env = spec.envs[sample];
            env.push_back(element);
            predicate.envs.push_back(env);
            predicate.outputs.push_back(make_literal_.make_literal(integer(kept ? 1 : 0)));
        }
        if (matched != wanted.value().size())
            return;
    }
    if (!dropped || predicate.envs.empty())
        return;
    const std::optional<const expr*> inner =
        solve(predicate, depth + 1, find_room(best, k_filter_overhead + measure_cost_.measure_cost(source)));
    if (inner.has_value())
        try_improve(make_functor_.make_functor(symbols_.filter, {make_lambda_.make_lambda(1, inner.value()), source}),
                    spec, best);
}

// map(f, filter(p, L)): the outputs are f's images of some of L's elements, in order; p's outputs say which (the
// first match of each output among the images), at the environment and the element itself
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::filter_before_map(
    const prog_spec& spec, size_t depth, const expr* body, size_t position, std::optional<const expr*>& best) {
    // two readings of which elements were kept when images repeat: each output's first match, and its last
    for (const bool forward : {true, false}) {
        prog_spec predicate{.envs = {}, .outputs = {}, .relation = k_prog_relation_truth};
        bool dropped = false;
        bool complete = true;
        for (size_t sample = 0; sample < spec.envs.size() && complete; ++sample) {
            const std::optional<values_t> elements = find_elements_.find_elements(spec.envs[sample][position]);
            const std::optional<values_t> wanted = find_elements_.find_elements(spec.outputs[sample]);
            complete = elements.has_value() && wanted.has_value();
            const size_t element_count = complete ? elements.value().size() : 0;
            std::vector<bool> kept(element_count, false);
            size_t matched = 0;
            for (size_t step = 0; step < element_count && complete; ++step) {
                const size_t at = forward ? step : element_count - 1 - step;
                values_t env = spec.envs[sample];
                env.push_back(elements.value()[at]);
                const std::optional<const expr*> image = interpret_.interpret(body, env, {});
                complete = image.has_value();
                const size_t next = forward ? matched : wanted.value().size() - 1 - matched;
                kept[at] = complete && matched < wanted.value().size() && wanted.value()[next] == image.value();
                matched += kept[at] ? 1 : 0;
                dropped = dropped || !kept[at];
            }
            complete = complete && matched == wanted.value().size();
            for (size_t at = 0; at < element_count && complete; ++at) {
                values_t env = spec.envs[sample];
                env.push_back(elements.value()[at]);
                predicate.envs.push_back(env);
                predicate.outputs.push_back(make_literal_.make_literal(integer(kept[at] ? 1 : 0)));
            }
        }
        if (!complete || !dropped || predicate.envs.empty())
            continue;
        const std::optional<const expr*> inner =
            solve(predicate, depth + 1, find_room(best, k_filtered_map_overhead + measure_cost_.measure_cost(body)));
        if (!inner.has_value())
            continue;
        const expr* filtered = make_functor_.make_functor(
            symbols_.filter, {make_lambda_.make_lambda(1, inner.value()), make_input(spec, position)});
        try_improve(make_functor_.make_functor(symbols_.map, {make_lambda_.make_lambda(1, body), filtered}), spec,
                    best);
    }
}

// a tree map: an input tree of each output's shape; f's outputs are the output's values, at the environment and the
// tree fold's left result, value and right result
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::split_tree(const prog_spec& spec, size_t depth,
                                                                                  std::optional<const expr*>& best) {
    if (spec.relation != k_prog_relation_equal || spec.envs.empty())
        return;
    for (const expr* output : spec.outputs)
        if (!is_tree(output))
            return;
    for (size_t position = 0; position < spec.envs[0].size(); ++position) {
        bool shaped = true;
        for (size_t sample = 0; sample < spec.envs.size() && shaped; ++sample)
            shaped = same_shape(spec.envs[sample][position], spec.outputs[sample]);
        if (!shaped)
            continue;
        prog_spec body{.envs = {}, .outputs = {}, .relation = k_prog_relation_equal};
        for (size_t sample = 0; sample < spec.envs.size(); ++sample)
            collect_nodes(spec.envs[sample][position], spec.outputs[sample], spec.envs[sample], body);
        if (body.envs.empty())
            continue;
        const std::optional<const expr*> inner = solve(body, depth + 1, find_room(best, k_tree_map_overhead));
        if (!inner.has_value())
            continue;
        const expr* step = make_functor_.make_functor(
            symbols_.node, {make_index_.make_index(2), inner.value(), make_index_.make_index(0)});
        try_improve(make_functor_.make_functor(symbols_.tree_fold,
                                               {make_lambda_.make_lambda(3, step),
                                                make_functor_.make_functor(symbols_.leaf, {}),
                                                make_input(spec, position)}),
                    spec, best);
    }
}

// a count, a sum or a tree sum of a function of the elements: the function a hole, checked through the frame
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::fill_aggregates(
    const prog_spec& spec, std::optional<const expr*>& best) {
    if (spec.relation != k_prog_relation_equal || spec.envs.empty())
        return;
    for (const expr* output : spec.outputs)
        if (!find_literal_value_.find_value(output).has_value())
            return;
    const expr* hole = make_var_.make_var(k_prog_hole_marker);
    const expr* zero = make_literal_.make_literal(integer(0));
    for (size_t position = 0; position < spec.envs[0].size(); ++position) {
        const expr* input = make_input(spec, position);
        const std::optional<std::vector<values_t>> inputs = find_column_lists(spec, position);
        if (inputs.has_value()) {
            fill_list_aggregates(spec, input, inputs.value(), hole, zero, best);
            continue;
        }
        bool trees = true;
        for (const std::vector<const expr*>& env : spec.envs)
            trees = trees && is_tree(env[position]);
        if (!trees)
            continue;
        const expr* step = make_functor_.make_functor(
            symbols_.add, {make_functor_.make_functor(symbols_.add, {make_index_.make_index(2), hole}),
                           make_index_.make_index(0)});
        prog_hole sum{.frames = {make_functor_.make_functor(symbols_.tree_fold,
                                                            {make_lambda_.make_lambda(3, step), zero, input})},
                      .marker = hole, .scope_envs = {}, .exemplar = zero, .spec = spec, .max_size = hole_size_,
                      .max_terms = sub_terms_};
        for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
            values_t values;
            collect_values(spec.envs[sample][position], values);
            for (const expr* value : values) {
                values_t env = spec.envs[sample];
                env.push_back(make_placeholder(sum.scope_envs.size()));
                env.push_back(value);
                env.push_back(make_placeholder(sum.scope_envs.size() + k_right_placeholder_shift));
                sum.scope_envs.push_back(env);
            }
        }
        try_fill(sum, spec, best);
    }
}

// a count `length(filter(lam(□), L))` and a sum `fold(lam(lam(#1 + □)), 0, L)` over an input list
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::fill_list_aggregates(
    const prog_spec& spec, const expr* input, const std::vector<values_t>& inputs, const expr* hole, const expr* zero,
    std::optional<const expr*>& best) {
    prog_hole count{.frames = {make_functor_.make_functor(
                        symbols_.length, {make_functor_.make_functor(
                                             symbols_.filter, {make_lambda_.make_lambda(1, hole), input})})},
                    .marker = hole, .scope_envs = {}, .exemplar = zero, .spec = spec,
                    .max_size = hole_size_, .max_terms = sub_terms_};
    prog_hole sum{.frames = {make_functor_.make_functor(
                      symbols_.fold,
                      {make_lambda_.make_lambda(2, make_functor_.make_functor(symbols_.add,
                                                                              {make_index_.make_index(1), hole})),
                       zero, input})},
                  .marker = hole, .scope_envs = {}, .exemplar = zero, .spec = spec, .max_size = hole_size_,
                  .max_terms = sub_terms_};
    for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
        for (const expr* element : inputs[sample]) {
            values_t env = spec.envs[sample];
            env.push_back(element);
            count.scope_envs.push_back(env);
            values_t accumulated = spec.envs[sample];
            accumulated.push_back(make_placeholder(sum.scope_envs.size()));
            accumulated.push_back(element);
            sum.scope_envs.push_back(accumulated);
        }
    }
    try_fill(count, spec, best);
    try_fill(sum, spec, best);
}

// under a `sort` (a permutation or set of the outputs), a map or filter whose elements' order is lost: the function a
// hole over the input's elements, checked through the frame
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::fill_unordered(
    const prog_spec& spec, std::optional<const expr*>& best) {
    const bool unordered = spec.relation == k_prog_relation_permutation || spec.relation == k_prog_relation_set;
    if (!unordered || spec.envs.empty())
        return;
    std::optional<const expr*> element;
    for (const expr* output : spec.outputs) {
        const std::optional<values_t> elements = find_elements_.find_elements(output);
        if (!elements.has_value())
            return;
        if (!element.has_value() && !elements.value().empty())
            element = elements.value()[0];
    }
    if (!element.has_value())
        return;
    const expr* hole = make_var_.make_var(k_prog_hole_marker);
    const expr* zero = make_literal_.make_literal(integer(0));
    const expr* exemplar =
        find_literal_value_.find_value(element.value()).has_value() ? zero
                                                                     : make_functor_.make_functor(symbols_.nil, {});
    const expr* nil = make_functor_.make_functor(symbols_.nil, {});
    for (size_t position = 0; position < spec.envs[0].size(); ++position) {
        const std::optional<std::vector<values_t>> inputs = find_column_lists(spec, position);
        const expr* input = make_input(spec, position);
        bool trees = true;
        for (const values_t& env : spec.envs)
            trees = trees && is_tree(env[position]);
        if (trees)
            fill_listed_tree(spec, position, input, hole, exemplar, nil, best);
        if (!inputs.has_value())
            continue;
        prog_hole mapped{.frames = {make_functor_.make_functor(symbols_.map,
                                                               {make_lambda_.make_lambda(1, hole), input})},
                         .marker = hole, .scope_envs = {}, .exemplar = exemplar, .spec = spec,
                         .max_size = hole_size_, .max_terms = sub_terms_};
        prog_hole filtered{.frames = {make_functor_.make_functor(symbols_.filter,
                                                                 {make_lambda_.make_lambda(1, hole), input})},
                           .marker = hole, .scope_envs = {}, .exemplar = zero, .spec = spec,
                           .max_size = hole_size_, .max_terms = sub_terms_};
        for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
            for (const expr* value : inputs.value()[sample]) {
                values_t env = spec.envs[sample];
                env.push_back(value);
                mapped.scope_envs.push_back(env);
                filtered.scope_envs.push_back(env);
            }
        }
        try_fill(mapped, spec, best);
        try_fill(filtered, spec, best);
    }
}

// a tree's values listed (in order, the order lost anyway): a function of each value a hole
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::fill_listed_tree(
    const prog_spec& spec, size_t position, const expr* input, const expr* hole, const expr* exemplar, const expr* nil,
    std::optional<const expr*>& best) {
    const expr* step = make_functor_.make_functor(
        symbols_.append, {make_index_.make_index(2),
                          make_functor_.make_functor(symbols_.cons, {hole, make_index_.make_index(0)})});
    prog_hole listed{.frames = {make_functor_.make_functor(symbols_.tree_fold,
                                                           {make_lambda_.make_lambda(3, step), nil, input})},
                     .marker = hole, .scope_envs = {}, .exemplar = exemplar, .spec = spec,
                     .max_size = hole_size_, .max_terms = sub_terms_};
    for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
        values_t values;
        collect_values(spec.envs[sample][position], values);
        for (const expr* value : values) {
            values_t env = spec.envs[sample];
            env.push_back(nil);
            env.push_back(value);
            env.push_back(nil);
            listed.scope_envs.push_back(env);
        }
    }
    try_fill(listed, spec, best);
}

// a helper used twice: c(g(a), g(b)) for two inputs a, b of one kind, g found once, as a hole (or a count or sum of
// one) over the inputs' values, and written `let(lam(g), c(app(#0, a), app(#0, b)))`
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::fill_helpers(const prog_spec& spec,
                                                                                    std::optional<const expr*>& best) {
    if (spec.relation != k_prog_relation_equal || spec.envs.empty() || spec.envs[0].size() < 2)
        return;
    bool numbers = true;
    bool lists = true;
    for (const expr* output : spec.outputs) {
        numbers = numbers && find_literal_value_.find_value(output).has_value();
        lists = lists && find_elements_.find_elements(output).has_value();
    }
    if (!numbers && !lists)
        return;
    const expr* hole = make_var_.make_var(k_prog_hole_marker);
    const expr* zero = make_literal_.make_literal(integer(0));
    const expr* nil = make_functor_.make_functor(symbols_.nil, {});
    const size_t positions = spec.envs[0].size();
    // the uses: ordered pairs of inputs of one kind (lists, or trees)
    std::vector<std::pair<size_t, size_t>> uses;
    std::vector<const expr*> arguments;
    for (size_t first = 0; first < positions; ++first) {
        for (size_t second = 0; second < positions; ++second) {
            const bool both_lists = find_column_lists(spec, first).has_value()
                                    && find_column_lists(spec, second).has_value();
            bool both_trees = true;
            for (const values_t& env : spec.envs)
                both_trees = both_trees && is_tree(env[first]) && is_tree(env[second]);
            if (first != second && (both_lists || both_trees))
                uses.emplace_back(first, second);
        }
    }
    if (uses.empty())
        return;
    for (const values_t& env : spec.envs)
        for (const auto& [first, second] : uses)
            for (const size_t position : {first, second})
                if (std::find(arguments.begin(), arguments.end(), env[position]) == arguments.end())
                    arguments.push_back(env[position]);
    const bool over_lists = find_elements_.find_elements(arguments[0]).has_value();
    // the helper's forms: a hole over the argument; a sum or a count of a hole over its elements
    const expr* input = make_index_.make_index(0);
    std::vector<std::pair<const expr*, std::vector<values_t>>> forms;
    std::vector<values_t> plain;
    for (const expr* argument : arguments)
        plain.push_back(values_t{argument});
    forms.emplace_back(hole, plain);
    if (numbers && over_lists)
        collect_list_forms(arguments, hole, zero, input, forms);
    if (numbers && !over_lists)
        collect_tree_form(arguments, hole, zero, input, forms);
    std::vector<uint32_t> combiners;
    if (numbers)
        combiners = {symbols_.add, symbols_.sub, symbols_.mul, symbols_.max, symbols_.min};
    if (lists)
        combiners = {symbols_.append};
    for (const auto& [form, scope_envs] : forms) {
        if (scope_envs.empty())
            continue;
        // a helper is worth a larger search: it is the whole program but its combination
        prog_hole helper{.frames = {}, .marker = hole, .scope_envs = scope_envs,
                         .exemplar = form == hole && lists ? nil : zero, .spec = spec, .max_size = hole_size_,
                         .max_terms = top_terms_ / k_helper_terms_share};
        for (const auto& [first, second] : uses) {
            for (const uint32_t combiner : combiners) {
                const bool symmetric = combiner != symbols_.sub && combiner != symbols_.append;
                if (symmetric && second < first)
                    continue;
                // under the `let`, the helper is #0 and every input one further out
                const expr* call_first = make_functor_.make_functor(
                    symbols_.application,
                    {make_index_.make_index(0), make_index_.make_index(positions - first)});
                const expr* call_second = make_functor_.make_functor(
                    symbols_.application,
                    {make_index_.make_index(0), make_index_.make_index(positions - second)});
                helper.frames.push_back(make_functor_.make_functor(
                    symbols_.binding, {make_lambda_.make_lambda(1, form),
                                       make_functor_.make_functor(combiner, {call_first, call_second})}));
            }
        }
        try_fill(helper, spec, best);
    }
}

// a helper over lists: the sum `fold(lam(lam(#1 + □)), 0, #0)` and the count `length(filter(lam(□), #0))` of a hole
// over the elements
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::collect_list_forms(
    const values_t& arguments, const expr* hole, const expr* zero, const expr* input,
    std::vector<std::pair<const expr*, std::vector<values_t>>>& forms) {
    std::vector<values_t> summed;
    std::vector<values_t> counted;
    for (const expr* argument : arguments) {
        const values_t elements = find_elements_.find_elements(argument).value();
        for (const expr* element : elements) {
            summed.push_back(values_t{argument, make_placeholder(summed.size()), element});
            counted.push_back(values_t{argument, element});
        }
    }
    forms.emplace_back(make_functor_.make_functor(
                           symbols_.fold, {make_lambda_.make_lambda(2, make_functor_.make_functor(
                                                                symbols_.add, {make_index_.make_index(1), hole})),
                                           zero, input}),
                       summed);
    forms.emplace_back(make_functor_.make_functor(
                           symbols_.length, {make_functor_.make_functor(
                                                symbols_.filter, {make_lambda_.make_lambda(1, hole), input})}),
                       counted);
}

// a helper over trees: the sum `tfold(lams(3, #2 + □ + #0), 0, #0)` of a hole over the values
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::collect_tree_form(
    const values_t& arguments, const expr* hole, const expr* zero, const expr* input,
    std::vector<std::pair<const expr*, std::vector<values_t>>>& forms) {
    std::vector<values_t> summed;
    for (const expr* argument : arguments) {
        values_t values;
        collect_values(argument, values);
        for (const expr* value : values)
            summed.push_back(values_t{argument, make_placeholder(summed.size()), value,
                                      make_placeholder(summed.size() + k_right_placeholder_shift)});
    }
    const expr* step = make_functor_.make_functor(
        symbols_.add, {make_functor_.make_functor(symbols_.add, {make_index_.make_index(2), hole}),
                       make_index_.make_index(0)});
    forms.emplace_back(
        make_functor_.make_functor(symbols_.tree_fold, {make_lambda_.make_lambda(3, step), zero, input}), summed);
}

PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::try_fill(const prog_hole& hole,
                                                                                const prog_spec& spec,
                                                                                std::optional<const expr*>& best) {
    if (hole.scope_envs.empty() || hole.frames.empty() || solves_ >= max_solves_)
        return;
    // the content may make the whole no larger than the best so far less one (the frame's hole counts one node)
    const size_t room = find_room(best, measure_cost_.measure_cost(hole.frames[0]) - 2);
    if (room == 0)
        return;
    prog_hole bounded = hole;
    bounded.max_size = std::min(hole.max_size, room);
    ++solves_;
    const std::optional<const expr*> filled = fill_hole_.fill_hole(bounded);
    if (filled.has_value())
        try_improve(filled.value(), spec, best);
}

// the candidate, when it meets the specification at every environment and is smaller than the best so far
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::try_improve(const expr* candidate,
                                                                                   const prog_spec& spec,
                                                                                   std::optional<const expr*>& best) {
    if (best.has_value() && measure_cost_.measure_cost(best.value()) <= measure_cost_.measure_cost(candidate))
        return;
    for (size_t sample = 0; sample < spec.envs.size(); ++sample) {
        const std::optional<const expr*> value = interpret_.interpret(candidate, spec.envs[sample], {});
        const bool meets =
            value.has_value() && match_relation_.match(spec.relation, value.value(), spec.outputs[sample]);
        if (!meets)
            return;
    }
    best = candidate;
}

// the elements of the input at this position in every environment, when it is a list in each
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE std::optional<std::vector<typename PROG_DECOMPOSING_HYPOTHESES::values_t>>
PROG_DECOMPOSING_HYPOTHESES::find_column_lists(const prog_spec& spec, size_t position) const {
    std::vector<values_t> lists;
    for (const values_t& env : spec.envs) {
        const std::optional<values_t> elements = find_elements_.find_elements(env[position]);
        if (!elements.has_value())
            return std::nullopt;
        lists.push_back(elements.value());
    }
    return lists;
}

PROG_DECOMPOSING_HYPOTHESES_TEMPLATE bool PROG_DECOMPOSING_HYPOTHESES::is_tree(const expr* value) const {
    const expr::functor* functor = std::get_if<expr::functor>(&value->content);
    const bool leaf = functor != nullptr && functor->id == symbols_.leaf && functor->args.empty();
    const bool node = functor != nullptr && functor->id == symbols_.node && functor->args.size() == 3;
    return leaf || node;
}

PROG_DECOMPOSING_HYPOTHESES_TEMPLATE bool PROG_DECOMPOSING_HYPOTHESES::same_shape(const expr* left,
                                                                                  const expr* right) const {
    if (!is_tree(left) || !is_tree(right))
        return false;
    const expr::functor& left_node = std::get<expr::functor>(left->content);
    const expr::functor& right_node = std::get<expr::functor>(right->content);
    if (left_node.id != right_node.id)
        return false;
    return left_node.id == symbols_.leaf
           || (same_shape(left_node.args[0], right_node.args[0]) && same_shape(left_node.args[2], right_node.args[2]));
}

// each node's value, at the environment with the fold's left result, the value and the right result
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::collect_nodes(const expr* in, const expr* out,
                                                                                     const values_t& env,
                                                                                     prog_spec& body) const {
    const expr::functor& input_node = std::get<expr::functor>(in->content);
    if (input_node.id != symbols_.node)
        return;
    const expr::functor& output_node = std::get<expr::functor>(out->content);
    values_t extended = env;
    extended.push_back(output_node.args[0]);
    extended.push_back(input_node.args[1]);
    extended.push_back(output_node.args[2]);
    body.envs.push_back(extended);
    body.outputs.push_back(output_node.args[1]);
    collect_nodes(input_node.args[0], output_node.args[0], env, body);
    collect_nodes(input_node.args[2], output_node.args[2], env, body);
}

PROG_DECOMPOSING_HYPOTHESES_TEMPLATE void PROG_DECOMPOSING_HYPOTHESES::collect_values(const expr* tree,
                                                                                      values_t& values) const {
    const expr::functor* functor = std::get_if<expr::functor>(&tree->content);
    const bool node = functor != nullptr && functor->id == symbols_.node && functor->args.size() == 3;
    if (!node)
        return;
    values.push_back(functor->args[1]);
    collect_values(functor->args[0], values);
    collect_values(functor->args[2], values);
}

// a value for a variable the hole's content should not read (a sum's running total): varied, so a constant is not
// mistaken for it (were it always 0, the literal 0 would be pruned as the same term as the variable)
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE const expr* PROG_DECOMPOSING_HYPOTHESES::make_placeholder(size_t index) {
    const size_t spread = (index * k_placeholder_stride) % k_placeholder_modulus;
    return make_literal_.make_literal(integer(spread) - integer(k_placeholder_offset));
}

// the index of the variable at this position of the environments (the last is `#0`)
PROG_DECOMPOSING_HYPOTHESES_TEMPLATE const expr* PROG_DECOMPOSING_HYPOTHESES::make_input(const prog_spec& spec,
                                                                                         size_t position) {
    return make_index_.make_index(spec.envs[0].size() - 1 - position);
}

#undef PROG_DECOMPOSING_HYPOTHESES
#undef PROG_DECOMPOSING_HYPOTHESES_TEMPLATE

#endif
