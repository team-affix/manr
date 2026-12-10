#ifndef DEFAULT_CASE_REWRITER_HPP
#define DEFAULT_CASE_REWRITER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/default_term_enumerator.hpp"
#include "value_objects/default_banked_term.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/term.hpp"
#include "value_objects/traced_cut.hpp"
#include "value_objects/type.hpp"

// The most shares proposed for a cut, unless the caller says otherwise.
inline constexpr size_t k_default_default_max_rewrites = 4;

// Compresses a table of `case`s, the shape the lookup starts from, by the common values of its leaves. A table is a
// cut that is a whole `case` whose arms take the params in order; an arm whose body is again such a case is
// a table within it (the lookup nests one per input), and any other arm is a leaf. Every row the cut sees ends in one
// leaf. The rewrites are smaller tables that agree with it on every row, each checked by the one rule:
//
// - Sharing. A term that gives the outputs of several leaves, wherever they are in the nesting, replaces them all with
//   one helper: leaves whose input was 2 and 3, giving 4 and 9, both become x·x. An arm no row reaches is dropped, and
//   so is an arm whose helper is its case's default's. The terms are the enumerated ones and the candidates proposed
//   for each two neighbouring leaves' rows together, which is where constants come from (x + 10).
// - Rekeying. Leaves that share helpers are grouped, and the smallest enumerated term or split whose value tells the
//   groups apart on every row becomes the one key of a flat case: case(less(x, y), true, f, g). When none does, a
//   condition that sets one group apart becomes a case on it, and the rest of the table stays, as a helper, for the
//   rows on the other side.
//
// The enumerated terms are the core's generic synthesizer; the candidates and splits are whatever the solver injects.
template<typename IEnumerateTerms, typename ICollectCandidates, typename IFindSplits, typename ICompareValues,
         typename IPrintValue, typename IReadTerm, typename IWriteTerm, typename IMakeDefinition, typename IMakeLiteral,
         typename IMakeCase, typename IMakeName>
struct default_case_rewriter {
    default_case_rewriter(IEnumerateTerms& enumerate_terms, ICollectCandidates& collect_candidates,
                          IFindSplits& find_splits,
                  ICompareValues& compare_values, IPrintValue& print_value, IReadTerm& read_term,
                  IWriteTerm& write_term, IMakeDefinition& make_definition, IMakeLiteral& make_literal,
                  IMakeCase& make_case, IMakeName& make_name, size_t max_rewrites = k_default_default_max_rewrites);
    std::vector<std::shared_ptr<const function_definition>> rewrite_cut(const traced_cut& traced) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;
    using replaced_t = std::map<const function_definition*, definition_t>;
    struct entry {
        std::optional<term> key;
        std::any key_value;
        definition_t definition;
        std::optional<size_t> table;
        std::vector<size_t> rows;
    };
    struct table {
        term subject;
        const type* key_type;
        std::vector<entry> entries;
    };
    struct leaf {
        definition_t definition;
        std::vector<size_t> rows;
    };
    struct search {
        const traced_cut& traced;
        std::vector<table> tables;
        std::vector<leaf> leaves;
        function_signature arm_signature;
    };
    struct shared {
        term built;
        std::vector<bool> fits;
        long long gain;
    };
    // Orders shares by gain, highest first.
    struct shared_comparer {
        bool operator()(const shared& left, const shared& right) const;
    };
    // Orders terms by size, smallest first.
    struct size_comparer {
        bool operator()(const default_banked_term* left, const default_banked_term* right) const;
    };
    // Orders splits by the rows their helper's side takes, most first.
    struct split_comparer {
        bool operator()(const std::pair<size_t, const default_banked_term*>& left,
                        const std::pair<size_t, const default_banked_term*>& right) const;
    };

    std::optional<size_t> read_table(search& state, const expression& e, node_id root,
                                     const std::vector<size_t>& rows) const;
    void share_leaves(search& state, const std::vector<default_banked_term>& bank,
                      std::vector<definition_t>& rewrites) const;
    std::vector<default_banked_term> collect_neighbours(const search& state) const;
    void rekey_leaves(search& state, const std::vector<default_banked_term>& bank,
                      std::vector<definition_t>& rewrites) const;
    std::optional<definition_t> find_flat_case(const search& state, const std::vector<definition_t>& helpers,
                                               const std::vector<std::vector<bool>>& fits,
                                               const std::vector<const default_banked_term*>& keys,
                                               const std::vector<bool>& live) const;
    std::optional<size_t> find_helper(const std::vector<definition_t>& helpers,
                                      const std::vector<std::vector<bool>>& fits,
                                      const std::vector<size_t>& rows) const;
    definition_t build_table(const search& state, size_t index, const replaced_t& replaced,
                             const std::vector<bool>& live) const;
    definition_t write_case(const search& state, term subject, const type* key_type,
                            const std::vector<std::pair<std::optional<entry>, definition_t>>& arms) const;

    IEnumerateTerms& enumerate_terms_;
    ICollectCandidates& collect_candidates_;
    IFindSplits& find_splits_;
    ICompareValues& compare_values_;
    IPrintValue& print_value_;
    IReadTerm& read_term_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    IMakeLiteral& make_literal_;
    IMakeCase& make_case_;
    IMakeName& make_name_;
    size_t max_rewrites_;
};

#define DEFAULT_CASE_REWRITER_TEMPLATE                                                                                 \
    template<typename IEnumerateTerms, typename ICollectCandidates, typename IFindSplits, typename ICompareValues,     \
             typename IPrintValue, typename IReadTerm, typename IWriteTerm, typename IMakeDefinition,                  \
             typename IMakeLiteral, typename IMakeCase, typename IMakeName>
#define DEFAULT_CASE_REWRITER                                                                                          \
    default_case_rewriter<IEnumerateTerms, ICollectCandidates, IFindSplits, ICompareValues, IPrintValue, IReadTerm,    \
                  IWriteTerm, IMakeDefinition, IMakeLiteral, IMakeCase, IMakeName>

DEFAULT_CASE_REWRITER_TEMPLATE
DEFAULT_CASE_REWRITER::default_case_rewriter(IEnumerateTerms& enumerate_terms, ICollectCandidates& collect_candidates,
                             IFindSplits& find_splits, ICompareValues& compare_values, IPrintValue& print_value,
                             IReadTerm& read_term, IWriteTerm& write_term, IMakeDefinition& make_definition,
                             IMakeLiteral& make_literal, IMakeCase& make_case, IMakeName& make_name,
                             size_t max_rewrites)
    : enumerate_terms_(enumerate_terms)
    , collect_candidates_(collect_candidates)
    , find_splits_(find_splits)
    , compare_values_(compare_values)
    , print_value_(print_value)
    , read_term_(read_term)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , make_literal_(make_literal)
    , make_case_(make_case)
    , make_name_(make_name)
    , max_rewrites_(max_rewrites) {}

DEFAULT_CASE_REWRITER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> DEFAULT_CASE_REWRITER::rewrite_cut(
    const traced_cut& traced) const {
    std::vector<definition_t> rewrites;
    if (!traced.cut.frontier.empty()) return rewrites;
    search state{.traced = traced, .tables = {}, .leaves = {}, .arm_signature = {}};
    std::vector<size_t> rows;
    for (size_t row = 0; row < traced.rows.size(); ++row)
        rows.push_back(row);
    if (!read_table(state, *traced.cut.expression, traced.cut.root, rows).has_value()) return rewrites;
    std::vector<std::vector<std::any>> inputs;
    for (const cut_row& row : traced.rows)
        inputs.push_back(row.example.inputs);
    const std::shared_ptr<const std::vector<default_banked_term>> banked =
        enumerate_terms_.enumerate_terms(traced.signature.parameter_types, inputs);
    const std::vector<default_banked_term>& bank = *banked;
    share_leaves(state, bank, rewrites);
    rekey_leaves(state, bank, rewrites);
    return rewrites;
}

// Reads the case under `root` as a table, and every arm whose body is again such a case as a table within it; which
// entry each of the rows takes; and the leaves, in order. Nothing if `root` is not such a case.
DEFAULT_CASE_REWRITER_TEMPLATE
std::optional<size_t> DEFAULT_CASE_REWRITER::read_table(search& state, const expression& e, node_id root,
                                                const std::vector<size_t>& rows) const {
    const node::call* call = std::get_if<node::call>(&e.nodes.at(root).content);
    if (call == nullptr || call->definition->name != "case") return std::nullopt;
    const size_t parameter_count = state.traced.signature.parameter_types.size();
    if (call->children.size() < parameter_count + 2) return std::nullopt;
    const size_t key_count = (call->children.size() - parameter_count - 2) / 2;
    for (size_t index = 0; index < parameter_count; ++index) {
        const node::param* argument =
            std::get_if<node::param>(&e.nodes.at(call->children[2 * key_count + 2 + index]).content);
        if (argument == nullptr || argument->index != index) return std::nullopt;
    }
    const term subject = read_term_.read_term(expression{.parameter_types = e.parameter_types,
                                                         .root = call->children.front(),
                                                         .nodes = e.nodes});
    const definition_t subject_definition =
        make_definition_.make_definition("subject", write_term_.write_term(e.parameter_types, subject));
    table read{.subject = subject,
               .key_type = std::get<function_signature>(call->definition->function_type->content).parameter_types[0],
               .entries = {}};
    for (size_t index = 0; index <= key_count; ++index) {
        const bool is_default = index == key_count;
        const node::reference* reference =
            std::get_if<node::reference>(&e.nodes.at(call->children[2 * index + (is_default ? 1 : 2)]).content);
        if (reference == nullptr || reference->definition->expression == nullptr) return std::nullopt;
        entry made{.key = std::nullopt, .key_value = {}, .definition = reference->definition, .table = std::nullopt,
                   .rows = {}};
        if (!is_default) {
            const node::call* key = std::get_if<node::call>(&e.nodes.at(call->children[2 * index + 1]).content);
            if (key == nullptr || !key->children.empty()) return std::nullopt;
            record scratch{.output = {}, .steps = 0, .evaluations = {}};
            size_t remaining_steps = k_default_default_steps_per_call;
            made.key = term{.content = term::call{.definition = key->definition, .children = {}}};
            made.key_value = key->definition->callable(scratch, remaining_steps, nullptr);
        }
        read.entries.push_back(std::move(made));
    }
    state.arm_signature = std::get<function_signature>(read.entries.back().definition->function_type->content);
    for (const size_t row : rows) {
        std::any subject_value;
        try {
            record scratch{.output = {}, .steps = 0, .evaluations = {}};
            size_t remaining_steps = k_default_default_steps_per_call;
            subject_value = subject_definition->callable(scratch, remaining_steps,
                                                         state.traced.rows[row].example.inputs.data());
        } catch (const evaluation_failure&) {
            return std::nullopt;
        }
        size_t taken = key_count;
        for (size_t index = 0; index < key_count && taken == key_count; ++index)
            if (compare_values_.compare_values(read.key_type, subject_value, read.entries[index].key_value))
                taken = index;
        read.entries[taken].rows.push_back(row);
    }
    const size_t index = state.tables.size();
    state.tables.push_back(read);
    for (size_t position = 0; position < read.entries.size(); ++position) {
        const entry& read_entry = read.entries[position];
        const expression& body = *read_entry.definition->expression;
        const std::optional<size_t> within = read_table(state, body, body.root, read_entry.rows);
        state.tables[index].entries[position].table = within;
        if (!within.has_value()) state.leaves.push_back(leaf{.definition = read_entry.definition,
                                                             .rows = read_entry.rows});
    }
    return index;
}

// Proposes, for the terms that fit the most leaves, the table with those leaves sharing one helper made of the term;
// of terms that fit the same leaves, the one that gains the most. A helper is replaced everywhere or not at all, so a
// term fits a leaf only if it fits every leaf with the same helper.
DEFAULT_CASE_REWRITER_TEMPLATE
void DEFAULT_CASE_REWRITER::share_leaves(search& state, const std::vector<default_banked_term>& bank,
                                 std::vector<definition_t>& rewrites) const {
    const type* const output_type = state.traced.signature.return_type;
    const std::vector<default_banked_term> neighbours = collect_neighbours(state);
    std::vector<const default_banked_term*> terms;
    for (const default_banked_term& kept : bank)
        terms.push_back(&kept);
    for (const default_banked_term& kept : neighbours)
        terms.push_back(&kept);
    std::vector<shared> found;
    for (const default_banked_term* const term_pointer : terms) {
        const default_banked_term& kept = *term_pointer;
        if (kept.value_type != output_type) continue;
        shared candidate{.built = kept.built, .fits = std::vector<bool>(state.leaves.size(), false), .gain = 0};
        std::map<const function_definition*, bool> definition_fits;
        for (const leaf& read : state.leaves) {
            bool fits = true;
            for (const size_t row : read.rows)
                fits = fits && compare_values_.compare_values(output_type, kept.values[row],
                                                              state.traced.rows[row].example.output);
            const auto [found_definition, inserted] = definition_fits.emplace(read.definition.get(), fits);
            if (!inserted) found_definition->second = found_definition->second && fits;
        }
        std::map<const function_definition*, bool> counted;
        size_t fitted_leaves = 0;
        for (size_t index = 0; index < state.leaves.size(); ++index) {
            const leaf& read = state.leaves[index];
            if (!definition_fits.at(read.definition.get())) continue;
            candidate.fits[index] = true;
            if (read.rows.empty()) continue;
            ++fitted_leaves;
            if (!counted.emplace(read.definition.get(), true).second) continue;
            candidate.gain += static_cast<long long>(read.definition->expression->nodes.size());
        }
        if (fitted_leaves < 2) continue;
        candidate.gain += 2 * static_cast<long long>(fitted_leaves) - static_cast<long long>(kept.size);
        if (candidate.gain > 0) found.push_back(std::move(candidate));
    }
    std::stable_sort(found.begin(), found.end(), shared_comparer());
    std::vector<shared> distinct;
    for (shared& candidate : found) {
        bool repeated = false;
        for (const shared& kept : distinct)
            repeated = repeated || kept.fits == candidate.fits;
        if (!repeated && distinct.size() < max_rewrites_) distinct.push_back(std::move(candidate));
    }
    found = std::move(distinct);
    const std::vector<bool> live(state.traced.rows.size(), true);
    for (const shared& chosen : found) {
        const definition_t helper = make_definition_.make_definition(
            make_name_.make_name(), write_term_.write_term(state.arm_signature.parameter_types, chosen.built));
        replaced_t replaced;
        for (size_t index = 0; index < state.leaves.size(); ++index)
            if (chosen.fits[index]) replaced[state.leaves[index].definition.get()] = helper;
        rewrites.push_back(build_table(state, 0, replaced, live));
    }
}

// The candidates proposed for each two neighbouring leaves' rows together, as terms with their values on every row of
// the cut; a candidate that fails on a row is left out.
DEFAULT_CASE_REWRITER_TEMPLATE
std::vector<default_banked_term> DEFAULT_CASE_REWRITER::collect_neighbours(const search& state) const {
    std::vector<default_banked_term> collected;
    std::vector<const leaf*> reached;
    for (const leaf& read : state.leaves)
        if (!read.rows.empty()) reached.push_back(&read);
    for (size_t index = 0; index + 1 < reached.size(); ++index) {
        if (reached[index]->definition == reached[index + 1]->definition) continue;
        std::vector<example> rows;
        for (const size_t row : reached[index]->rows)
            rows.push_back(state.traced.rows[row].example);
        for (const size_t row : reached[index + 1]->rows)
            rows.push_back(state.traced.rows[row].example);
        for (const definition_t& candidate : collect_candidates_.collect_candidates(state.traced.signature, rows)) {
            std::vector<std::any> values;
            try {
                for (const cut_row& row : state.traced.rows) {
                    record scratch{.output = {}, .steps = 0, .evaluations = {}};
                    size_t remaining_steps = k_default_default_steps_per_call;
                    values.push_back(candidate->callable(scratch, remaining_steps, row.example.inputs.data()));
                }
            } catch (const evaluation_failure&) {
                continue;
            }
            collected.push_back(default_banked_term{.built = read_term_.read_term(*candidate->expression),
                                            .value_type = state.traced.signature.return_type,
                                            .values = std::move(values),
                                            .size = candidate->expression->nodes.size()});
        }
    }
    return collected;
}

// Proposes, when leaves share helpers, the smallest flat case keyed by a term whose every value has a helper that
// gives the outputs of all the rows with that value (find_flat_case). And each of the conditions whose one side a
// single helper fits, the most rows first and no two setting apart the same rows, keys a case between that helper and
// the rest: the rest's own flat case when it has one, or else the table again without the rows set apart.
DEFAULT_CASE_REWRITER_TEMPLATE
void DEFAULT_CASE_REWRITER::rekey_leaves(search& state, const std::vector<default_banked_term>& bank,
                                 std::vector<definition_t>& rewrites) const {
    const size_t row_count = state.traced.rows.size();
    std::vector<definition_t> helpers;
    for (const leaf& read : state.leaves)
        if (!read.rows.empty() && std::find(helpers.begin(), helpers.end(), read.definition) == helpers.end())
            helpers.push_back(read.definition);
    if (helpers.size() < 2) return;
    std::vector<std::vector<bool>> fits(helpers.size(), std::vector<bool>(row_count, false));
    for (size_t helper = 0; helper < helpers.size(); ++helper) {
        for (size_t row = 0; row < row_count; ++row) {
            const example& seen = state.traced.rows[row].example;
            try {
                record scratch{.output = {}, .steps = 0, .evaluations = {}};
                size_t remaining_steps = k_default_default_steps_per_call;
                fits[helper][row] = compare_values_.compare_values(
                    state.traced.signature.return_type,
                    helpers[helper]->callable(scratch, remaining_steps, seen.inputs.data()), seen.output);
            } catch (const evaluation_failure&) {
                fits[helper][row] = false;
            }
        }
    }
    const std::vector<default_banked_term> splits = find_splits_.find_splits(bank);
    std::vector<const default_banked_term*> keys;
    for (const default_banked_term& kept : bank)
        keys.push_back(&kept);
    for (const default_banked_term& kept : splits)
        keys.push_back(&kept);
    std::stable_sort(keys.begin(), keys.end(), size_comparer());
    const std::vector<bool> all_rows(row_count, true);
    const std::optional<definition_t> flat = find_flat_case(state, helpers, fits, keys, all_rows);
    if (flat.has_value()) rewrites.push_back(flat.value());
    std::vector<std::pair<size_t, const default_banked_term*>> splits_found;
    for (const default_banked_term* const key_pointer : keys) {
        const default_banked_term& kept = *key_pointer;
        if (!std::holds_alternative<std::type_index>(kept.value_type->content)) continue;
        std::map<std::string, std::vector<size_t>> rows_of_value;
        for (size_t row = 0; row < row_count; ++row)
            rows_of_value[print_value_.print_value(kept.value_type, kept.values[row])].push_back(row);
        if (rows_of_value.size() != 2) continue;
        size_t split_rows = 0;
        size_t sides_fitted = 0;
        for (const auto& [printed, side] : rows_of_value) {
            if (!find_helper(helpers, fits, side).has_value()) continue;
            ++sides_fitted;
            split_rows = std::max(split_rows, side.size());
        }
        if (sides_fitted == 1) splits_found.emplace_back(split_rows, &kept);
    }
    std::stable_sort(splits_found.begin(), splits_found.end(), split_comparer());
    std::vector<std::vector<bool>> sides_written;
    for (const auto& [split_rows, key_pointer] : splits_found) {
        if (sides_written.size() >= max_rewrites_) break;
        const default_banked_term& kept = *key_pointer;
        std::map<std::string, std::vector<size_t>> rows_of_value;
        for (size_t row = 0; row < row_count; ++row)
            rows_of_value[print_value_.print_value(kept.value_type, kept.values[row])].push_back(row);
        for (const auto& [printed, side] : rows_of_value) {
            const std::optional<size_t> chosen = find_helper(helpers, fits, side);
            if (side.size() != split_rows || !chosen.has_value()) continue;
            std::vector<bool> live(row_count, true);
            for (const size_t row : side)
                live[row] = false;
            if (std::find(sides_written.begin(), sides_written.end(), live) != sides_written.end()) break;
            sides_written.push_back(live);
            const std::optional<definition_t> rest_flat = find_flat_case(state, helpers, fits, keys, live);
            const definition_t rest =
                rest_flat.has_value() ? rest_flat.value() : build_table(state, 0, replaced_t(), live);
            std::vector<std::pair<std::optional<entry>, definition_t>> arms;
            arms.emplace_back(entry{.key = term{.content = term::call{
                                                    .definition = make_literal_.make_literal(
                                                        kept.value_type, kept.values[side.front()]),
                                                    .children = {}}},
                                    .key_value = {}, .definition = nullptr, .table = std::nullopt, .rows = {}},
                              helpers[chosen.value()]);
            arms.emplace_back(std::nullopt, rest);
            rewrites.push_back(write_case(state, kept.built, kept.value_type, arms));
            break;
        }
    }
}

// The smallest flat case over the live rows, keyed by a term whose every value on them has a helper that gives the
// outputs of all the rows with that value; the helper with the most values is the default. One value for each helper
// but the default, and fewer keys than the leaves the live rows reach. Constant helpers are still a lookup, not
// groups: with more than one, they are shared before a flat case is made. A row two helpers both fit (max(x, y) where
// x = y) may go to either.
DEFAULT_CASE_REWRITER_TEMPLATE
std::optional<typename DEFAULT_CASE_REWRITER::definition_t> DEFAULT_CASE_REWRITER::find_flat_case(
    const search& state, const std::vector<definition_t>& helpers, const std::vector<std::vector<bool>>& fits,
    const std::vector<const default_banked_term*>& keys, const std::vector<bool>& live) const {
    std::vector<definition_t> live_helpers;
    size_t reached = 0;
    for (const leaf& read : state.leaves) {
        bool reaches = false;
        for (const size_t row : read.rows)
            reaches = reaches || live[row];
        if (!reaches) continue;
        ++reached;
        if (std::find(live_helpers.begin(), live_helpers.end(), read.definition) == live_helpers.end())
            live_helpers.push_back(read.definition);
    }
    size_t literals = 0;
    for (const definition_t& helper : live_helpers) {
        const bool literal = helper->expression->nodes.size() == 1 &&
                             std::holds_alternative<node::call>(helper->expression->nodes.begin()->second.content);
        literals += literal ? 1 : 0;
    }
    if (live_helpers.size() < 2 || live_helpers.size() >= reached || literals > 1) return std::nullopt;
    std::optional<definition_t> best;
    size_t best_score = 0;
    for (const default_banked_term* const key_pointer : keys) {
        const default_banked_term& kept = *key_pointer;
        if (!std::holds_alternative<std::type_index>(kept.value_type->content)) continue;
        std::map<std::string, std::vector<size_t>> rows_of_value;
        for (size_t row = 0; row < live.size(); ++row)
            if (live[row]) rows_of_value[print_value_.print_value(kept.value_type, kept.values[row])].push_back(row);
        if (rows_of_value.size() < 2) continue;
        std::vector<size_t> helper_of_value;
        std::vector<size_t> values_per_helper(helpers.size(), 0);
        bool tells_apart = true;
        for (const auto& [printed, side] : rows_of_value) {
            const std::optional<size_t> chosen = find_helper(helpers, fits, side);
            tells_apart = tells_apart && chosen.has_value();
            if (!tells_apart) break;
            helper_of_value.push_back(chosen.value());
            ++values_per_helper[chosen.value()];
        }
        if (!tells_apart) continue;
        const size_t fallback = static_cast<size_t>(
            std::max_element(values_per_helper.begin(), values_per_helper.end()) - values_per_helper.begin());
        const size_t new_keys = rows_of_value.size() - values_per_helper[fallback];
        const size_t score = kept.size + 2 * new_keys;
        if (new_keys + 1 > live_helpers.size() || new_keys + 1 >= reached || (best.has_value() && score >= best_score))
            continue;
        std::vector<std::pair<std::optional<entry>, definition_t>> arms;
        size_t position = 0;
        for (const auto& [printed, side] : rows_of_value) {
            const size_t helper = helper_of_value[position++];
            if (helper == fallback) continue;
            arms.emplace_back(entry{.key = term{.content = term::call{
                                                    .definition = make_literal_.make_literal(
                                                        kept.value_type, kept.values[side.front()]),
                                                    .children = {}}},
                                    .key_value = {}, .definition = nullptr, .table = std::nullopt, .rows = {}},
                              helpers[helper]);
        }
        arms.emplace_back(std::nullopt, helpers[fallback]);
        best = write_case(state, kept.built, kept.value_type, arms);
        best_score = score;
    }
    return best;
}

// The first helper that gives the outputs of all the rows.
DEFAULT_CASE_REWRITER_TEMPLATE
std::optional<size_t> DEFAULT_CASE_REWRITER::find_helper(const std::vector<definition_t>& helpers,
                                                 const std::vector<std::vector<bool>>& fits,
                                                 const std::vector<size_t>& rows) const {
    for (size_t helper = 0; helper < helpers.size(); ++helper) {
        bool fits_rows = true;
        for (const size_t row : rows)
            fits_rows = fits_rows && fits[helper][row];
        if (fits_rows) return helper;
    }
    return std::nullopt;
}

// Builds a table again with some leaves' definitions replaced, keeping only the rows marked live: an entry no live row
// reaches is dropped, and so is one whose definition ends up the default's. A table left with no keys is its default.
DEFAULT_CASE_REWRITER_TEMPLATE
typename DEFAULT_CASE_REWRITER::definition_t DEFAULT_CASE_REWRITER::build_table(const search& state, size_t index,
                                                                const replaced_t& replaced,
                                                                const std::vector<bool>& live) const {
    const table& read = state.tables[index];
    std::vector<std::pair<std::optional<entry>, definition_t>> arms;
    for (const entry& read_entry : read.entries) {
        const bool is_default = !read_entry.key.has_value();
        bool reached = false;
        for (const size_t row : read_entry.rows)
            reached = reached || live[row];
        if (!reached && !is_default) continue;
        definition_t definition = read_entry.definition;
        if (read_entry.table.has_value()) {
            definition = build_table(state, read_entry.table.value(), replaced, live);
        } else {
            const auto found = replaced.find(read_entry.definition.get());
            if (found != replaced.end()) definition = found->second;
        }
        arms.emplace_back(is_default ? std::nullopt : std::optional<entry>(read_entry), definition);
    }
    const definition_t fallback = arms.back().second;
    std::vector<std::pair<std::optional<entry>, definition_t>> kept;
    for (std::pair<std::optional<entry>, definition_t>& arm : arms)
        if (!arm.first.has_value() || arm.second != fallback) kept.push_back(std::move(arm));
    if (kept.size() == 1) return fallback;
    return write_case(state, read.subject, read.key_type, kept);
}

// Writes a case over the cut's params: the subject, a key and an arm each, the default (the arm with no key), then the
// params in order.
DEFAULT_CASE_REWRITER_TEMPLATE
typename DEFAULT_CASE_REWRITER::definition_t DEFAULT_CASE_REWRITER::write_case(
    const search& state, term subject, const type* key_type,
    const std::vector<std::pair<std::optional<entry>, definition_t>>& arms) const {
    std::vector<term> children{std::move(subject)};
    for (const auto& [keyed, definition] : arms) {
        if (!keyed.has_value()) continue;
        children.push_back(keyed.value().key.value());
        children.push_back(term{.content = term::reference{.definition = definition}});
    }
    children.push_back(term{.content = term::reference{.definition = arms.back().second}});
    for (size_t index = 0; index < state.traced.signature.parameter_types.size(); ++index)
        children.push_back(term{.content = term::param{.index = index}});
    const term built{.content = term::call{
                         .definition = make_case_.make_case(key_type, arms.size() - 1, state.arm_signature),
                         .children = std::move(children)}};
    return make_definition_.make_definition(make_name_.make_name(),
                                            write_term_.write_term(state.traced.signature.parameter_types, built));
}

DEFAULT_CASE_REWRITER_TEMPLATE
bool DEFAULT_CASE_REWRITER::shared_comparer::operator()(const shared& left, const shared& right) const {
    return left.gain > right.gain;
}

DEFAULT_CASE_REWRITER_TEMPLATE
bool DEFAULT_CASE_REWRITER::size_comparer::operator()(const default_banked_term* left,
                                                      const default_banked_term* right) const {
    return left->size < right->size;
}

DEFAULT_CASE_REWRITER_TEMPLATE
bool DEFAULT_CASE_REWRITER::split_comparer::operator()(const std::pair<size_t, const default_banked_term*>& left,
                                               const std::pair<size_t, const default_banked_term*>& right) const {
    return left.first > right.first;
}

#undef DEFAULT_CASE_REWRITER_TEMPLATE
#undef DEFAULT_CASE_REWRITER

#endif
