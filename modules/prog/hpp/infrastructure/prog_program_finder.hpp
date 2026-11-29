#ifndef PROG_PROGRAM_FINDER_HPP
#define PROG_PROGRAM_FINDER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/prog_enumeration.hpp"
#include "value_objects/prog_spec.hpp"

constexpr size_t k_prog_default_max_probes = 24;

// The smallest program that meets a specification (`prog_spec`: environments, outputs, and the relation a value must
// have to its output), of at most `max_size` nodes and `max_terms` terms, by enumeration: over the first
// `k_prog_default_max_probes` environments (the probes), a candidate then checked on the rest.
template<typename IEnumerate>
struct prog_program_finder {
    prog_program_finder(IEnumerate& enumerate);
    std::optional<const expr*> find_program(const prog_spec& spec, size_t max_size, size_t max_terms);
private:
    IEnumerate& enumerate_;
};

#define PROG_PROGRAM_FINDER_TEMPLATE template<typename IEnumerate>
#define PROG_PROGRAM_FINDER          prog_program_finder<IEnumerate>

PROG_PROGRAM_FINDER_TEMPLATE PROG_PROGRAM_FINDER::prog_program_finder(IEnumerate& enumerate)
    : enumerate_(enumerate) {}

PROG_PROGRAM_FINDER_TEMPLATE std::optional<const expr*> PROG_PROGRAM_FINDER::find_program(const prog_spec& spec,
                                                                                          size_t max_size,
                                                                                          size_t max_terms) {
    if (spec.envs.empty())
        return std::nullopt;
    const size_t probes = std::min(spec.envs.size(), k_prog_default_max_probes);
    return enumerate_.enumerate(prog_enumeration{
        .envs = std::vector<std::vector<const expr*>>(spec.envs.begin(), spec.envs.begin() + static_cast<long>(probes)),
        .exemplars = spec.outputs,
        .spec = spec,
        .frames = {},
        .marker = nullptr,
        .max_size = max_size,
        .max_terms = max_terms});
}

#undef PROG_PROGRAM_FINDER
#undef PROG_PROGRAM_FINDER_TEMPLATE

#endif
