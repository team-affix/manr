#ifndef PROG_HOLE_FILLER_HPP
#define PROG_HOLE_FILLER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/prog_enumeration.hpp"
#include "value_objects/prog_hole.hpp"

constexpr size_t k_prog_default_max_scope_envs = 64;

// A frame with its hole filled (`prog_hole`: the frame `length(filter(lam(□), #0))`, or a helper
// `let(lam(□), app(#0, #2) - app(#0, #1))`), the content enumerated over the environments of the hole's own scope (at
// most `k_prog_default_max_scope_envs`), each candidate checked by evaluating the filled frame on the specification.
template<typename IEnumerate>
struct prog_hole_filler {
    prog_hole_filler(IEnumerate& enumerate);
    std::optional<const expr*> fill_hole(const prog_hole& hole);
private:
    IEnumerate& enumerate_;
};

#define PROG_HOLE_FILLER_TEMPLATE template<typename IEnumerate>
#define PROG_HOLE_FILLER          prog_hole_filler<IEnumerate>

PROG_HOLE_FILLER_TEMPLATE PROG_HOLE_FILLER::prog_hole_filler(IEnumerate& enumerate)
    : enumerate_(enumerate) {}

PROG_HOLE_FILLER_TEMPLATE std::optional<const expr*> PROG_HOLE_FILLER::fill_hole(const prog_hole& hole) {
    if (hole.scope_envs.empty() || hole.spec.envs.empty())
        return std::nullopt;
    const size_t scope = std::min(hole.scope_envs.size(), k_prog_default_max_scope_envs);
    return enumerate_.enumerate(prog_enumeration{
        .envs = std::vector<std::vector<const expr*>>(hole.scope_envs.begin(),
                                                      hole.scope_envs.begin() + static_cast<long>(scope)),
        .exemplars = {hole.exemplar},
        .spec = hole.spec,
        .frames = hole.frames,
        .marker = hole.marker,
        .max_size = hole.max_size,
        .max_terms = hole.max_terms});
}

#undef PROG_HOLE_FILLER
#undef PROG_HOLE_FILLER_TEMPLATE

#endif
