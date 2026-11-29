#ifndef PW_HOLE_MATCHER_HPP
#define PW_HOLE_MATCHER_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"

// Matches a branch's output, which may hold extension terms (holes, `?k`), against the value a model produced: true
// when some binding of the holes makes them equal, consistent with `bindings`, which it extends on success only. The
// holes `bindings` already gives are substituted first, on both sides, so a label settled by earlier bindings is
// compared by the domain (`7 - ?2` with `?2 = 2` against 5). A hole matches anything. Two functors of the same id and
// arity match argument by argument. Anything else holding holes is handed to the domain, which solves for them
// (`2 * ?2` against 10 gives `?2 = 5`), possibly in terms of other holes (`?1 + ?2` against 7 gives `?2 = 7 - ?1`),
// which a later match pins. Bindings stay closed: no bound value holds a bound hole. An output without holes matches
// only the identical value.
template<typename ISolveHoles, typename ISubstituteHoles, typename IFindHole>
struct pw_hole_matcher {
    pw_hole_matcher(ISolveHoles& solve_holes, ISubstituteHoles& substitute_holes, IFindHole& find_hole);
    bool match(const expr* pattern, const expr* value, std::map<uint32_t, const expr*>& bindings);
private:
    bool match_within(const expr* pattern, const expr* value, std::map<uint32_t, const expr*>& bindings);
    bool bind(uint32_t hole, const expr* value, std::map<uint32_t, const expr*>& bindings);
    void close(std::map<uint32_t, const expr*>& bindings);

    ISolveHoles& solve_holes_;
    ISubstituteHoles& substitute_holes_;
    IFindHole& find_hole_;
};

#define PW_HOLE_MATCHER_TEMPLATE template<typename ISolveHoles, typename ISubstituteHoles, typename IFindHole>
#define PW_HOLE_MATCHER          pw_hole_matcher<ISolveHoles, ISubstituteHoles, IFindHole>

PW_HOLE_MATCHER_TEMPLATE PW_HOLE_MATCHER::pw_hole_matcher(ISolveHoles& solve_holes,
                                                          ISubstituteHoles& substitute_holes,
                                                          IFindHole& find_hole)
    : solve_holes_(solve_holes)
    , substitute_holes_(substitute_holes)
    , find_hole_(find_hole) {}

PW_HOLE_MATCHER_TEMPLATE bool PW_HOLE_MATCHER::match(
    const expr* pattern, const expr* value, std::map<uint32_t, const expr*>& bindings) {
    if (pattern == value)
        return true;
    const expr* settled_pattern = substitute_holes_.substitute_holes(pattern, bindings);
    const expr* settled_value = substitute_holes_.substitute_holes(value, bindings);
    if (settled_pattern == settled_value)
        return true;
    const bool holed =
        find_hole_.find_hole(settled_pattern) != nullptr || find_hole_.find_hole(settled_value) != nullptr;
    if (!holed) {
        const bool settled = settled_pattern != pattern || settled_value != value;
        return settled && solve_holes_.solve_holes(settled_pattern, settled_value, bindings).has_value();
    }
    std::map<uint32_t, const expr*> trial = bindings;
    if (!match_within(settled_pattern, settled_value, trial))
        return false;
    close(trial);
    bindings = trial;
    return true;
}

PW_HOLE_MATCHER_TEMPLATE bool PW_HOLE_MATCHER::match_within(
    const expr* pattern, const expr* value, std::map<uint32_t, const expr*>& bindings) {
    if (pattern == value)
        return true;
    const expr::var* hole = std::get_if<expr::var>(&pattern->content);
    if (hole != nullptr)
        return bind(hole->index, value, bindings);
    const bool holed_pattern = find_hole_.find_hole(pattern) != nullptr;
    if (!holed_pattern && find_hole_.find_hole(value) == nullptr)
        return false;
    if (!holed_pattern)
        return match_within(value, pattern, bindings);
    const expr::functor& p = std::get<expr::functor>(pattern->content);
    const expr::functor* v = std::get_if<expr::functor>(&value->content);
    const bool alike = v != nullptr && v->id == p.id && v->args.size() == p.args.size();
    if (alike) {
        std::map<uint32_t, const expr*> trial = bindings;
        bool matched = true;
        for (size_t position = 0; matched && position < p.args.size(); ++position)
            matched = match_within(p.args[position], v->args[position], trial);
        if (matched) {
            bindings = trial;
            return true;
        }
    }
    const std::optional<std::map<uint32_t, const expr*>> solved = solve_holes_.solve_holes(pattern, value, bindings);
    if (!solved.has_value())
        return false;
    for (const auto& [hole, bound] : solved.value())
        if (!bind(hole, bound, bindings))
            return false;
    return true;
}

PW_HOLE_MATCHER_TEMPLATE bool PW_HOLE_MATCHER::bind(
    uint32_t hole, const expr* value, std::map<uint32_t, const expr*>& bindings) {
    const auto bound = bindings.find(hole);
    if (bound != bindings.end())
        return bound->second == value;
    bindings.emplace(hole, value);
    return true;
}

// substitutes the bindings into one another until none holds a bound hole (each pass settles one more level)
PW_HOLE_MATCHER_TEMPLATE void PW_HOLE_MATCHER::close(std::map<uint32_t, const expr*>& bindings) {
    for (size_t pass = 0; pass < bindings.size(); ++pass) {
        bool changed = false;
        for (auto& [hole, bound] : bindings) {
            const expr* settled = substitute_holes_.substitute_holes(bound, bindings);
            changed = changed || settled != bound;
            bound = settled;
        }
        if (!changed)
            return;
    }
}

#undef PW_HOLE_MATCHER
#undef PW_HOLE_MATCHER_TEMPLATE

#endif
