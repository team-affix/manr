#ifndef PW_UNCOVERED_BRANCH_FINDER_HPP
#define PW_UNCOVERED_BRANCH_FINDER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/pw_coverage.hpp"
#include "value_objects/pw_symbols.hpp"

constexpr size_t k_pw_max_label_fillers = 24;

// Finds the branches an otherwise does not already reproduce. A branch `case(key, value)` is covered when the
// otherwise's value at `key` matches `value`: equal, or equal under a binding of the holes either holds (an unknown
// label `?1`, or `2 * ?2`), with one binding shared by every branch of the call, which is returned with them. Labels
// are matched in passes, so that a hole is pinned before it is guessed: first those holding at most one hole, then the
// rest, then once more those that failed and hold a hole (a later binding may settle them). An otherwise the domain
// cannot evaluate (e.g. one holding an extension term) covers nothing. A branch whose key holds holes and that is still
// not covered (a filter stops at `lt(0, ?1)`) is tried last with the key's unbound holes at each of `fillers` in turn
// (the domain's 0 and 1), then at each part of its own label (at most `k_pw_max_label_fillers`: an element of a sorted
// list), and is covered under the first binding where the model reproduces it. A `when` branch is
// never covered: it is not a data point. Dropping a covered branch drops its holes, so this assumes they occur nowhere
// outside the piecewise.
template<typename IEvaluateAt, typename IMatch, typename ISubstituteHoles, typename IFindHole,
         typename ICollectHoles>
struct pw_uncovered_branch_finder {
    pw_uncovered_branch_finder(IEvaluateAt& evaluate_at,
                               IMatch& match,
                               ISubstituteHoles& substitute_holes,
                               IFindHole& find_hole,
                               ICollectHoles& collect_holes,
                               pw_symbols symbols,
                               std::vector<const expr*> fillers);
    pw_coverage find_uncovered(const std::vector<const expr*>& branches, const expr* otherwise);
private:
    bool try_cover_by_filling(const expr* otherwise, const expr* key, const expr* label,
                              std::map<uint32_t, const expr*>& bindings);

    IEvaluateAt& evaluate_at_;
    IMatch& match_;
    ISubstituteHoles& substitute_holes_;
    IFindHole& find_hole_;
    ICollectHoles& collect_holes_;
    pw_symbols symbols_;
    std::vector<const expr*> fillers_;
};

#define PW_UNCOVERED_BRANCH_FINDER_TEMPLATE                                                                \
    template<typename IEvaluateAt, typename IMatch, typename ISubstituteHoles, typename IFindHole,        \
             typename ICollectHoles>
#define PW_UNCOVERED_BRANCH_FINDER \
    pw_uncovered_branch_finder<IEvaluateAt, IMatch, ISubstituteHoles, IFindHole, ICollectHoles>

PW_UNCOVERED_BRANCH_FINDER_TEMPLATE PW_UNCOVERED_BRANCH_FINDER::pw_uncovered_branch_finder(
    IEvaluateAt& evaluate_at,
    IMatch& match,
    ISubstituteHoles& substitute_holes,
    IFindHole& find_hole,
    ICollectHoles& collect_holes,
    pw_symbols symbols,
    std::vector<const expr*> fillers)
    : evaluate_at_(evaluate_at)
    , match_(match)
    , substitute_holes_(substitute_holes)
    , find_hole_(find_hole)
    , collect_holes_(collect_holes)
    , symbols_(symbols)
    , fillers_(std::move(fillers)) {}

PW_UNCOVERED_BRANCH_FINDER_TEMPLATE pw_coverage PW_UNCOVERED_BRANCH_FINDER::find_uncovered(
    const std::vector<const expr*>& branches, const expr* otherwise) {
    std::map<uint32_t, const expr*> bindings;
    std::vector<std::optional<const expr*>> produced(branches.size());
    std::vector<std::set<uint32_t>> holes(branches.size());
    std::vector<bool> covered(branches.size(), false);
    std::vector<bool> open(branches.size(), false);
    std::vector<bool> fillable(branches.size(), false);
    for (size_t index = 0; index < branches.size(); ++index) {
        const expr::functor& branch = std::get<expr::functor>(branches[index]->content);
        if (branch.id != symbols_.branch)
            continue;
        fillable[index] = find_hole_.find_hole(branch.args[0]) != nullptr;
        produced[index] = evaluate_at_.evaluate_at(otherwise, branch.args[0]);
        if (!produced[index].has_value())
            continue;
        collect_holes_.collect_holes(branch.args[1], holes[index]);
        open[index] = true;
        const bool deferred = holes[index].size() > 1;
        if (deferred)
            continue;
        open[index] = !holes[index].empty() || find_hole_.find_hole(produced[index].value()) != nullptr;
        covered[index] = match_.match(branch.args[1], produced[index].value(), bindings);
    }
    for (const bool retry : {false, true}) {
        for (size_t index = 0; index < branches.size(); ++index) {
            const bool waiting = open[index] && !covered[index] && (retry || holes[index].size() > 1);
            if (!waiting)
                continue;
            const expr::functor& branch = std::get<expr::functor>(branches[index]->content);
            covered[index] = match_.match(branch.args[1], produced[index].value(), bindings);
        }
    }
    for (size_t index = 0; index < branches.size(); ++index) {
        const bool left_to_fill = !covered[index] && fillable[index];
        if (!left_to_fill)
            continue;
        const expr::functor& branch = std::get<expr::functor>(branches[index]->content);
        covered[index] = try_cover_by_filling(otherwise, branch.args[0], branch.args[1], bindings);
    }
    pw_coverage coverage{.uncovered = {}, .bindings = bindings};
    for (size_t index = 0; index < branches.size(); ++index)
        if (!covered[index])
            coverage.uncovered.push_back(branches[index]);
    return coverage;
}

// tries the key's unbound holes at each filler in turn: covered at the first where the model's value there matches
// the label, under the bindings and the filled holes, which then join the bindings
PW_UNCOVERED_BRANCH_FINDER_TEMPLATE bool PW_UNCOVERED_BRANCH_FINDER::try_cover_by_filling(
    const expr* otherwise, const expr* key, const expr* label, std::map<uint32_t, const expr*>& bindings) {
    std::set<uint32_t> holes;
    collect_holes_.collect_holes(substitute_holes_.substitute_holes(key, bindings), holes);
    // the fixed fillers, then the parts of the label without holes (a sorted list's elements, a sum's value)
    std::vector<const expr*> candidates = fillers_;
    std::vector<const expr*> parts{label};
    while (!parts.empty() && candidates.size() < fillers_.size() + k_pw_max_label_fillers) {
        const expr* part = parts.back();
        parts.pop_back();
        const bool fresh = std::find(candidates.begin(), candidates.end(), part) == candidates.end();
        const bool holeless = find_hole_.find_hole(part) == nullptr;
        if (holeless && fresh)
            candidates.push_back(part);
        const expr::functor* functor = std::get_if<expr::functor>(&part->content);
        if (functor != nullptr)
            parts.insert(parts.end(), functor->args.begin(), functor->args.end());
    }
    for (const expr* filler : candidates) {
        std::map<uint32_t, const expr*> trial = bindings;
        for (const uint32_t hole : holes)
            trial.emplace(hole, filler);
        const std::optional<const expr*> value =
            evaluate_at_.evaluate_at(otherwise, substitute_holes_.substitute_holes(key, trial));
        if (!value.has_value())
            continue;
        if (!match_.match(substitute_holes_.substitute_holes(label, trial), value.value(), trial))
            continue;
        bindings = trial;
        return true;
    }
    return false;
}

#undef PW_UNCOVERED_BRANCH_FINDER
#undef PW_UNCOVERED_BRANCH_FINDER_TEMPLATE

#endif
