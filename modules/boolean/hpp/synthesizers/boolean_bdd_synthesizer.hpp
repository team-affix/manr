#ifndef BOOLEAN_BDD_SYNTHESIZER_HPP
#define BOOLEAN_BDD_SYNTHESIZER_HPP

#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// Proposes decision trees over the input bits that fit every row, written in `and`, `or` and `not`: one for each
// input that splits the rows, tested at the top. Below the top, each side splits on the input that tells its outputs
// apart best (the least entropy left, the lowest input on a tie), and so on, so logic that belongs together stays
// under one branch rather than spread over a flat cover. Trying every top keeps a greedy first choice, which a
// multiplexer's data inputs win over its selector, from hiding the small tree. Rows of one output give that constant
// alone (false for none). An input on which every row agrees
// leaves the other side unseen and free, so it is not tested at all. A side that is a constant folds into the
// branch: `x` and `not x` alone, else `x or ...`, `not x and ...` and their mirrors, and otherwise
// `(x and ...) or (not x and ...)`.
template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
struct boolean_bdd_synthesizer {
    boolean_bdd_synthesizer(IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                            std::shared_ptr<const function_definition> and_definition,
                            std::shared_ptr<const function_definition> or_definition,
                            std::shared_ptr<const function_definition> not_definition,
                            std::shared_ptr<const function_definition> true_definition,
                            std::shared_ptr<const function_definition> false_definition);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    using rows_t = std::vector<const example*>;

    term build_tree(const rows_t& rows, size_t input_count) const;
    term split_rows(const rows_t& rows, size_t input, size_t input_count) const;
    bool match_split(const rows_t& rows, size_t input) const;
    term join_branches(size_t input, term high, term low) const;
    bool match_constant(const term& built, bool value) const;

    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    std::shared_ptr<const function_definition> and_definition_;
    std::shared_ptr<const function_definition> or_definition_;
    std::shared_ptr<const function_definition> not_definition_;
    std::shared_ptr<const function_definition> true_definition_;
    std::shared_ptr<const function_definition> false_definition_;
};

#define BOOLEAN_BDD_SYNTHESIZER_TEMPLATE template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
#define BOOLEAN_BDD_SYNTHESIZER boolean_bdd_synthesizer<IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
BOOLEAN_BDD_SYNTHESIZER::boolean_bdd_synthesizer(IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                                 IMakeName& make_name,
                                                 std::shared_ptr<const function_definition> and_definition,
                                                 std::shared_ptr<const function_definition> or_definition,
                                                 std::shared_ptr<const function_definition> not_definition,
                                                 std::shared_ptr<const function_definition> true_definition,
                                                 std::shared_ptr<const function_definition> false_definition)
    : write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , and_definition_(std::move(and_definition))
    , or_definition_(std::move(or_definition))
    , not_definition_(std::move(not_definition))
    , true_definition_(std::move(true_definition))
    , false_definition_(std::move(false_definition)) {}

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_BDD_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    rows_t pointed;
    for (const example& row : rows)
        pointed.push_back(&row);
    std::vector<term> trees;
    for (size_t input = 0; input < signature.parameter_count; ++input) {
        if (!match_split(pointed, input)) continue;
        trees.push_back(split_rows(pointed, input, signature.parameter_count));
    }
    // Rows no input splits agree, or cannot be told apart.
    if (trees.empty()) trees.push_back(build_tree(pointed, 0));
    std::vector<std::shared_ptr<const function_definition>> proposed;
    for (const term& tree : trees)
        proposed.push_back(make_definition_.make_definition(
            make_name_.make_name(), write_terms_.write_terms(signature.parameter_count, {tree})));
    return proposed;
}

// Whether the rows disagree on their outputs and some take each value of the input.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
bool BOOLEAN_BDD_SYNTHESIZER::match_split(const rows_t& rows, size_t input) const {
    bool high_seen = false;
    bool low_seen = false;
    bool true_seen = false;
    bool false_seen = false;
    for (const example* const row : rows) {
        (row->inputs[input] ? high_seen : low_seen) = true;
        (row->output ? true_seen : false_seen) = true;
    }
    return high_seen && low_seen && true_seen && false_seen;
}

// The branch on an input between the trees for the rows on each side of it.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::split_rows(const rows_t& rows, size_t input, size_t input_count) const {
    rows_t high;
    rows_t low;
    for (const example* const row : rows)
        (row->inputs[input] ? high : low).push_back(row);
    return join_branches(input, build_tree(high, input_count), build_tree(low, input_count));
}

// The tree for some rows: a constant if they agree, else a branch on the input that splits them best. Recursive.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::build_tree(const rows_t& rows, size_t input_count) const {
    size_t ones = 0;
    for (const example* const row : rows)
        ones += row->output ? 1 : 0;
    const bool agree = ones == 0 || ones == rows.size();
    // Rows that disagree on equal inputs cannot be told apart: the likelier output stands for them all.
    const bool split_possible = !agree && input_count > 0;
    if (!split_possible) {
        const bool value = ones * 2 > rows.size();
        return term{.content = term::call{.definition = value ? true_definition_ : false_definition_,
                                          .children = {}}};
    }
    size_t best_input = input_count;
    double best_entropy = 0.0;
    for (size_t input = 0; input < input_count; ++input) {
        // Rows and ones on each side of the split: [side][0] rows, [side][1] ones.
        size_t counts[2][2] = {{0, 0}, {0, 0}};
        for (const example* const row : rows) {
            ++counts[row->inputs[input]][0];
            counts[row->inputs[input]][1] += row->output ? 1 : 0;
        }
        const bool splits = counts[0][0] > 0 && counts[1][0] > 0;
        if (!splits) continue;
        double entropy = 0.0;
        for (const auto& side : counts) {
            const double share_one = static_cast<double>(side[1]) / static_cast<double>(side[0]);
            for (const double share : {share_one, 1.0 - share_one})
                if (share > 0.0) entropy -= static_cast<double>(side[0]) * share * std::log2(share);
        }
        const bool better = best_input == input_count || entropy < best_entropy;
        if (!better) continue;
        best_input = input;
        best_entropy = entropy;
    }
    // Every input agrees across the rows, so they cannot be split.
    if (best_input == input_count) return build_tree(rows, 0);
    return split_rows(rows, best_input, input_count);
}

// The branch on an input between the trees for its high and low sides, a constant side folded in.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::join_branches(size_t input, term high, term low) const {
    const term tested{.content = term::param{.index = input}};
    const term negated{.content = term::call{.definition = not_definition_, .children = {tested}}};
    const bool high_true = match_constant(high, true);
    const bool high_false = match_constant(high, false);
    const bool low_true = match_constant(low, true);
    const bool low_false = match_constant(low, false);
    if (high_true && low_false) return tested;
    if (high_false && low_true) return negated;
    if (high_true) return term{.content = term::call{.definition = or_definition_, .children = {tested, low}}};
    if (high_false) return term{.content = term::call{.definition = and_definition_, .children = {negated, low}}};
    if (low_true) return term{.content = term::call{.definition = or_definition_, .children = {negated, high}}};
    if (low_false) return term{.content = term::call{.definition = and_definition_, .children = {tested, high}}};
    term high_branch{.content = term::call{.definition = and_definition_, .children = {tested, std::move(high)}}};
    term low_branch{.content = term::call{.definition = and_definition_, .children = {negated, std::move(low)}}};
    return term{.content = term::call{.definition = or_definition_,
                                      .children = {std::move(high_branch), std::move(low_branch)}}};
}

// Whether a tree is the constant `value`.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
bool BOOLEAN_BDD_SYNTHESIZER::match_constant(const term& built, bool value) const {
    const term::call* const call = std::get_if<term::call>(&built.content);
    return call != nullptr && call->definition == (value ? true_definition_ : false_definition_);
}

#undef BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_BDD_SYNTHESIZER

#endif
