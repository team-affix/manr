#ifndef PROG_ENUMERATIVE_HYPOTHESES_HPP
#define PROG_ENUMERATIVE_HYPOTHESES_HPP

#include <cstddef>
#include <map>
#include <optional>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/prog_spec.hpp"
#include "value_objects/pw_data_point.hpp"

constexpr size_t k_prog_default_max_program_size = 15;
constexpr size_t k_prog_default_max_terms = 250000;
constexpr size_t k_prog_default_min_points = 3;
constexpr size_t k_prog_default_max_searches = 3;

// Hypothesis source: the smallest program that reproduces every sample, found by the enumerator (`prog_enumerator`
// through `find_program`, at most `max_program_size` nodes and `max_terms` terms) over the data set's specification
// (`build_spec`: the samples without holes, which the piecewise rules bind afterwards; a tuple input is several
// inputs), closed by the piecewise rules. It needs `min_points` samples. Results are memoized per set of samples, and
// at most `max_searches` sets are searched (the piecewise rules ask again for every subset a model leaves; a subset
// rarely needs a program the whole set did not).
template<typename IBuildSpec, typename IFindProgram>
struct prog_enumerative_hypotheses {
    prog_enumerative_hypotheses(IBuildSpec& build_spec,
                                IFindProgram& find_program,
                                size_t max_program_size = k_prog_default_max_program_size,
                                size_t max_terms = k_prog_default_max_terms,
                                size_t min_points = k_prog_default_min_points,
                                size_t max_searches = k_prog_default_max_searches);
    void propose_hypotheses(const std::vector<pw_data_point>& points, std::vector<const expr*>& out);
private:
    IBuildSpec& build_spec_;
    IFindProgram& find_program_;
    size_t max_program_size_;
    size_t max_terms_;
    size_t min_points_;
    size_t max_searches_;
    std::map<std::vector<const expr*>, std::optional<const expr*>> memo_;
};

#define PROG_ENUMERATIVE_HYPOTHESES_TEMPLATE template<typename IBuildSpec, typename IFindProgram>
#define PROG_ENUMERATIVE_HYPOTHESES          prog_enumerative_hypotheses<IBuildSpec, IFindProgram>

PROG_ENUMERATIVE_HYPOTHESES_TEMPLATE PROG_ENUMERATIVE_HYPOTHESES::prog_enumerative_hypotheses(
    IBuildSpec& build_spec,
    IFindProgram& find_program,
    size_t max_program_size,
    size_t max_terms,
    size_t min_points,
    size_t max_searches)
    : build_spec_(build_spec)
    , find_program_(find_program)
    , max_program_size_(max_program_size)
    , max_terms_(max_terms)
    , min_points_(min_points)
    , max_searches_(max_searches)
    , memo_() {}

PROG_ENUMERATIVE_HYPOTHESES_TEMPLATE void PROG_ENUMERATIVE_HYPOTHESES::propose_hypotheses(
    const std::vector<pw_data_point>& points, std::vector<const expr*>& out) {
    std::vector<const expr*> key;
    for (const pw_data_point& point : points) {
        key.push_back(point.input);
        key.push_back(point.output);
    }
    auto known = memo_.find(key);
    if (known == memo_.end() && memo_.size() >= max_searches_)
        return;
    if (known == memo_.end()) {
        const prog_spec spec = build_spec_.build_spec(points);
        const std::optional<const expr*> found = spec.envs.size() < min_points_
                                                     ? std::nullopt
                                                     : find_program_.find_program(spec, max_program_size_, max_terms_);
        known = memo_.emplace(key, found).first;
    }
    if (known->second.has_value())
        out.push_back(known->second.value());
}

#undef PROG_ENUMERATIVE_HYPOTHESES
#undef PROG_ENUMERATIVE_HYPOTHESES_TEMPLATE

#endif
