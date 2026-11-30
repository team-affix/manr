#ifndef HOLE_SCOPE_DETECTOR_HPP
#define HOLE_SCOPE_DETECTOR_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/rewrite.hpp"

// Lifts a root rule set (rules that bind holes, so they must see every occurrence of a hole) to every subterm that
// holds every occurrence of its own holes: binding a hole there changes nothing outside it, so the subterm may be
// treated as a whole expression. A subterm without holes, and a bare hole, are skipped. The expression itself is such
// a subterm, so this also serves as the root list. Like `subterm_detector`, each rewrite rebuilds the path from its
// subterm up only when performed. Hole counts are memoized per expression (expressions are interned).
template<typename IDetectRoot, typename IMakeFunctor>
struct hole_scope_detector {
    hole_scope_detector(IDetectRoot& detect_root, IMakeFunctor& make_functor);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    using counts_t = std::map<uint32_t, size_t>;

    void detect_within(const expr* e, const counts_t& whole, std::vector<rewrite>& out);
    const counts_t& count_holes(const expr* e);

    IDetectRoot& detect_root_;
    IMakeFunctor& make_functor_;
    std::unordered_map<const expr*, counts_t> counts_;
};

#define HOLE_SCOPE_DETECTOR_TEMPLATE template<typename IDetectRoot, typename IMakeFunctor>
#define HOLE_SCOPE_DETECTOR          hole_scope_detector<IDetectRoot, IMakeFunctor>

HOLE_SCOPE_DETECTOR_TEMPLATE HOLE_SCOPE_DETECTOR::hole_scope_detector(IDetectRoot& detect_root,
                                                                      IMakeFunctor& make_functor)
    : detect_root_(detect_root)
    , make_functor_(make_functor)
    , counts_() {}

HOLE_SCOPE_DETECTOR_TEMPLATE void HOLE_SCOPE_DETECTOR::detect(const expr* e, std::vector<rewrite>& out) {
    const counts_t& whole = count_holes(e);
    detect_within(e, whole, out);
}

HOLE_SCOPE_DETECTOR_TEMPLATE void HOLE_SCOPE_DETECTOR::detect_within(const expr* e,
                                                                     const counts_t& whole,
                                                                     std::vector<rewrite>& out) {
    const counts_t& counts = count_holes(e);
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    const bool holds_holes = !counts.empty() && functor != nullptr;
    if (!holds_holes)
        return;
    bool owned = true;
    for (const auto& [hole, count] : counts)
        owned = owned && whole.at(hole) == count;
    if (owned)
        detect_root_.detect(e, out);
    for (size_t position = 0; position < functor->args.size(); ++position) {
        std::vector<rewrite> arg_rewrites;
        detect_within(functor->args[position], whole, arg_rewrites);
        for (rewrite& arg_rewrite : arg_rewrites) {
            out.push_back([this, functor, position, inner = std::move(arg_rewrite)]() -> const expr* {
                std::vector<const expr*> args = functor->args;
                args[position] = inner();
                return make_functor_.make_functor(functor->id, args);
            });
        }
    }
}

// How often each hole occurs in e. References stay valid: the map's nodes never move.
HOLE_SCOPE_DETECTOR_TEMPLATE const typename HOLE_SCOPE_DETECTOR::counts_t& HOLE_SCOPE_DETECTOR::count_holes(
    const expr* e) {
    const auto known = counts_.find(e);
    if (known != counts_.end())
        return known->second;
    counts_t counts;
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr)
        counts.emplace(hole->index, 1);
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    const size_t arity = functor == nullptr ? 0 : functor->args.size();
    for (size_t position = 0; position < arity; ++position)
        for (const auto& [index, count] : count_holes(functor->args[position]))
            counts[index] += count;
    return counts_.emplace(e, std::move(counts)).first->second;
}

#undef HOLE_SCOPE_DETECTOR
#undef HOLE_SCOPE_DETECTOR_TEMPLATE

#endif
