#ifndef DEFAULT_PIECEWISE_SYNTHESIZER_HPP
#define DEFAULT_PIECEWISE_SYNTHESIZER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// How deep conditions nest, how many partly solved splits are followed at each depth, and the largest enumerated term
// that scores an unsolved side, unless the caller says otherwise.
inline constexpr size_t k_default_default_max_split_depth = 3;
inline constexpr size_t k_default_default_max_split_branches = 6;
inline constexpr size_t k_default_default_max_cover_size = 3;

// Proposes a conditional, divide and conquer: a condition from the enumerated terms or the split finder splits the
// rows in two, and each side is fitted on its own rows alone by the leaf synthesizers or by an enumerated term, or
// split again, a few levels deep. The smallest conditional found is proposed. A data set one leaf already fits gets
// nothing here: the leaves propose it themselves.
template<typename IEnumerateTerms, typename ICollectCandidates, typename IFindSplits, typename ICompareValues,
         typename IReadTerm, typename IWriteTerm, typename IMakeDefinition>
struct default_piecewise_synthesizer {
    default_piecewise_synthesizer(IEnumerateTerms& enumerate_terms, ICollectCandidates& collect_candidates,
                          IFindSplits& find_splits, ICompareValues& compare_values, IReadTerm& read_term,
                          IWriteTerm& write_term, IMakeDefinition& make_definition, const type* condition_type,
                          std::any chosen_value, std::vector<std::shared_ptr<const function_definition>> choices,
                          size_t max_depth = k_default_default_max_split_depth,
                          size_t max_branches = k_default_default_max_split_branches,
                          size_t max_cover_size = k_default_default_max_cover_size);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using mask_t = std::vector<bool>;
    struct fit {
        term built;
        size_t size;
    };
    struct split {
        const default_banked_term* condition;
        mask_t taken;
    };
    struct partial {
        const split* condition;
        mask_t taken;
        mask_t other;
        std::optional<fit> taken_fit;
        std::optional<fit> other_fit;
        size_t solved_rows;
    };
    // Orders splits by their score, highest first: the rows a solved side fits, or the rows small terms cover.
    struct partial_comparer {
        bool operator()(const partial& left, const partial& right) const;
    };
    struct search {
        const function_signature& signature;
        const std::vector<example>& rows;
        const std::vector<default_banked_term>& bank;
        std::shared_ptr<const function_definition> choice;
        std::vector<split> splits;
        std::map<mask_t, std::optional<fit>> leaves;
    };

    std::optional<fit> fit_rows(search& state, const mask_t& mask, size_t depth) const;
    std::optional<fit> fit_leaf(search& state, const mask_t& mask) const;
    std::optional<fit> join_fits(const search& state, const split& condition, const std::optional<fit>& taken,
                                 const std::optional<fit>& other) const;
    size_t cover_rows(const search& state, const mask_t& mask) const;
    void add_split(search& state, const default_banked_term& condition, std::map<mask_t, size_t>& seen) const;

    IEnumerateTerms& enumerate_terms_;
    ICollectCandidates& collect_candidates_;
    IFindSplits& find_splits_;
    ICompareValues& compare_values_;
    IReadTerm& read_term_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* condition_type_;
    std::any chosen_value_;
    std::vector<std::shared_ptr<const function_definition>> choices_;
    size_t max_depth_;
    size_t max_branches_;
    size_t max_cover_size_;
};

#define DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE                                                                         \
    template<typename IEnumerateTerms, typename ICollectCandidates, typename IFindSplits, typename ICompareValues,     \
             typename IReadTerm, typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_PIECEWISE_SYNTHESIZER                                                                                  \
    default_piecewise_synthesizer<IEnumerateTerms, ICollectCandidates, IFindSplits, ICompareValues, IReadTerm,         \
                                  IWriteTerm,                                                                          \
                          IMakeDefinition>

DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
DEFAULT_PIECEWISE_SYNTHESIZER::default_piecewise_synthesizer(IEnumerateTerms& enumerate_terms,
                                                             ICollectCandidates& collect_candidates,
                                             IFindSplits& find_splits, ICompareValues& compare_values,
                                             IReadTerm& read_term, IWriteTerm& write_term,
                                             IMakeDefinition& make_definition, const type* condition_type,
                                             std::any chosen_value,
                                             std::vector<std::shared_ptr<const function_definition>> choices,
                                             size_t max_depth, size_t max_branches, size_t max_cover_size)
    : enumerate_terms_(enumerate_terms)
    , collect_candidates_(collect_candidates)
    , find_splits_(find_splits)
    , compare_values_(compare_values)
    , read_term_(read_term)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , condition_type_(condition_type)
    , chosen_value_(std::move(chosen_value))
    , choices_(std::move(choices))
    , max_depth_(max_depth)
    , max_branches_(max_branches)
    , max_cover_size_(max_cover_size) {}

DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_PIECEWISE_SYNTHESIZER::synthesize(
    const function_signature& signature,
                                                                             const std::vector<example>& rows) const {
    if (rows.size() < 2) return nullptr;
    std::shared_ptr<const function_definition> choice;
    for (const std::shared_ptr<const function_definition>& candidate : choices_) {
        const function_signature& choice_signature = std::get<function_signature>(candidate->function_type->content);
        const bool fits = choice_signature.return_type == signature.return_type &&
                          choice_signature.parameter_types ==
                              std::vector<const type*>{condition_type_, signature.return_type, signature.return_type};
        if (fits) choice = candidate;
    }
    if (choice == nullptr) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    for (const example& row : rows)
        inputs.push_back(row.inputs);
    const std::shared_ptr<const std::vector<default_banked_term>> banked =
        enumerate_terms_.enumerate_terms(signature.parameter_types, inputs);
    const std::vector<default_banked_term>& bank = *banked;
    search state{.signature = signature,
                 .rows = rows,
                 .bank = bank,
                 .choice = choice,
                 .splits = {},
                 .leaves = {}};
    const mask_t all(rows.size(), true);
    if (fit_leaf(state, all).has_value()) return nullptr;
    std::map<mask_t, size_t> seen;
    for (const default_banked_term& condition : bank)
        if (condition.value_type == condition_type_) add_split(state, condition, seen);
    const std::vector<default_banked_term> found_splits = find_splits_.find_splits(bank);
    for (const default_banked_term& condition : found_splits)
        add_split(state, condition, seen);
    const std::optional<fit> found = fit_rows(state, all, max_depth_);
    if (!found.has_value()) return nullptr;
    return make_definition_.make_definition("piecewise",
                                            write_term_.write_term(signature.parameter_types, found.value().built));
}

// Keeps a condition that splits the rows, unless a condition no larger already splits them the same way or the
// opposite way. A row is taken by the first branch when the condition gives the chosen value there.
DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
void DEFAULT_PIECEWISE_SYNTHESIZER::add_split(search& state, const default_banked_term& condition,
                                      std::map<mask_t, size_t>& seen) const {
    mask_t taken;
    for (const std::any& value : condition.values)
        taken.push_back(compare_values_.compare_values(condition_type_, value, chosen_value_));
    const bool all_taken = std::find(taken.begin(), taken.end(), false) == taken.end();
    const bool none_taken = std::find(taken.begin(), taken.end(), true) == taken.end();
    if (all_taken || none_taken) return;
    mask_t key = taken;
    if (!key.front()) key.flip();
    const auto found = seen.find(key);
    if (found != seen.end() && state.splits[found->second].condition->size <= condition.size) return;
    if (found != seen.end()) {
        state.splits[found->second] = split{.condition = &condition, .taken = std::move(taken)};
        return;
    }
    seen.emplace(std::move(key), state.splits.size());
    state.splits.push_back(split{.condition = &condition, .taken = std::move(taken)});
}

// The smallest fit of the masked rows: a leaf if one fits, otherwise the smallest conditional over two sides that each
// fit as a leaf, otherwise, a level deeper, a few conditionals whose unfitted sides are fitted the same way: first
// those with one side fitted, the most rows first, and those with neither, those whose sides small terms cover best
// first, each given at least half the branches when it has that many.
DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
std::optional<typename DEFAULT_PIECEWISE_SYNTHESIZER::fit> DEFAULT_PIECEWISE_SYNTHESIZER::fit_rows(search& state,
                                                                                                   const mask_t& mask,
                                                                                   size_t depth) const {
    const std::optional<fit> leaf = fit_leaf(state, mask);
    if (leaf.has_value() || depth == 0) return leaf;
    std::optional<fit> best;
    std::vector<partial> partials;
    std::vector<partial> unsolved;
    for (const split& condition : state.splits) {
        mask_t taken(mask.size(), false);
        mask_t other(mask.size(), false);
        size_t taken_count = 0;
        size_t other_count = 0;
        for (size_t row = 0; row < mask.size(); ++row) {
            if (!mask[row]) continue;
            taken[row] = condition.taken[row];
            other[row] = !condition.taken[row];
            taken_count += condition.taken[row] ? 1 : 0;
            other_count += condition.taken[row] ? 0 : 1;
        }
        if (taken_count == 0 || other_count == 0) continue;
        std::optional<fit> taken_fit = fit_leaf(state, taken);
        std::optional<fit> other_fit = fit_leaf(state, other);
        const std::optional<fit> joined = join_fits(state, condition, taken_fit, other_fit);
        if (joined.has_value() && (!best.has_value() || joined.value().size < best.value().size)) best = joined;
        if (taken_fit.has_value() && other_fit.has_value()) continue;
        const bool one_solved = taken_fit.has_value() || other_fit.has_value();
        const size_t solved_rows = !one_solved         ? cover_rows(state, taken) + cover_rows(state, other)
                                   : taken_fit.has_value() ? taken_count
                                                           : other_count;
        (one_solved ? partials : unsolved)
            .push_back(partial{.condition = &condition,
                               .taken = std::move(taken),
                               .other = std::move(other),
                               .taken_fit = std::move(taken_fit),
                               .other_fit = std::move(other_fit),
                               .solved_rows = solved_rows});
    }
    if (best.has_value() || depth == 1) return best;
    std::stable_sort(partials.begin(), partials.end(), partial_comparer());
    std::stable_sort(unsolved.begin(), unsolved.end(), partial_comparer());
    const size_t partials_wanted = std::min(partials.size(), max_branches_);
    const size_t unsolved_room = std::max(max_branches_ / 2, max_branches_ - partials_wanted);
    const size_t unsolved_kept = std::min(unsolved.size(), unsolved_room);
    if (partials.size() > max_branches_ - unsolved_kept) partials.resize(max_branches_ - unsolved_kept);
    for (size_t index = 0; index < unsolved_kept; ++index)
        partials.push_back(std::move(unsolved[index]));
    for (partial& followed : partials) {
        if (!followed.taken_fit.has_value()) followed.taken_fit = fit_rows(state, followed.taken, depth - 1);
        if (!followed.other_fit.has_value()) followed.other_fit = fit_rows(state, followed.other, depth - 1);
        const std::optional<fit> joined = join_fits(state, *followed.condition, followed.taken_fit, followed.other_fit);
        if (joined.has_value() && (!best.has_value() || joined.value().size < best.value().size)) best = joined;
    }
    return best;
}

// The most masked rows one small enumerated term gives the outputs of: how near a side is to a leaf.
DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
size_t DEFAULT_PIECEWISE_SYNTHESIZER::cover_rows(const search& state, const mask_t& mask) const {
    size_t most = 0;
    for (const default_banked_term& kept : state.bank) {
        if (kept.size > max_cover_size_) break;
        if (kept.value_type != state.signature.return_type) continue;
        size_t covered = 0;
        for (size_t row = 0; row < mask.size(); ++row)
            covered += mask[row] && compare_values_.compare_values(state.signature.return_type, kept.values[row],
                                                                   state.rows[row].output)
                           ? 1
                           : 0;
        most = std::max(most, covered);
    }
    return most;
}

// The smallest leaf fit of the masked rows: the smallest candidate the leaf synthesizers propose for them, or the
// smallest enumerated term that gives their outputs, whichever is smaller. Found once per mask.
DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
std::optional<typename DEFAULT_PIECEWISE_SYNTHESIZER::fit> DEFAULT_PIECEWISE_SYNTHESIZER::fit_leaf(search& state,
                                                                                   const mask_t& mask) const {
    const auto known = state.leaves.find(mask);
    if (known != state.leaves.end()) return known->second;
    std::vector<example> masked;
    for (size_t row = 0; row < mask.size(); ++row)
        if (mask[row]) masked.push_back(state.rows[row]);
    std::optional<fit> best;
    for (const default_banked_term& kept : state.bank) {
        if (kept.value_type != state.signature.return_type) continue;
        bool gives_outputs = true;
        for (size_t row = 0; row < mask.size() && gives_outputs; ++row)
            gives_outputs = !mask[row] || compare_values_.compare_values(state.signature.return_type, kept.values[row],
                                                                         state.rows[row].output);
        if (!gives_outputs) continue;
        best = fit{.built = kept.built, .size = kept.size};
        break;
    }
    for (const std::shared_ptr<const function_definition>& candidate :
         collect_candidates_.collect_candidates(state.signature, masked)) {
        const size_t size = candidate->expression->nodes.size();
        if (best.has_value() && best.value().size <= size) continue;
        best = fit{.built = read_term_.read_term(*candidate->expression), .size = size};
    }
    state.leaves.emplace(mask, best);
    return best;
}

// The conditional over two fitted sides, or nothing if a side has no fit.
DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
std::optional<typename DEFAULT_PIECEWISE_SYNTHESIZER::fit> DEFAULT_PIECEWISE_SYNTHESIZER::join_fits(
    const search& state, const split& condition, const std::optional<fit>& taken,
    const std::optional<fit>& other) const {
    if (!taken.has_value() || !other.has_value()) return std::nullopt;
    term built{.content = term::call{
                   .definition = state.choice,
                   .children = {condition.condition->built, taken.value().built, other.value().built}}};
    return fit{.built = std::move(built),
               .size = 1 + condition.condition->size + taken.value().size + other.value().size};
}

DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
bool DEFAULT_PIECEWISE_SYNTHESIZER::partial_comparer::operator()(const partial& left, const partial& right) const {
    return left.solved_rows > right.solved_rows;
}

#undef DEFAULT_PIECEWISE_SYNTHESIZER_TEMPLATE
#undef DEFAULT_PIECEWISE_SYNTHESIZER

#endif
