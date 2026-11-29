#ifndef PROG_SPEC_BUILDER_HPP
#define PROG_SPEC_BUILDER_HPP

#include <cstdint>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/prog_spec.hpp"
#include "value_objects/pw_data_point.hpp"

// The specification a data set states: its samples without holes (the piecewise rules bind those afterwards), each
// input an environment (a tuple `point(a, ..., z)` is several inputs, `#(k-1)` to `#0`), each output wanted equal.
template<typename IFindHole>
struct prog_spec_builder {
    prog_spec_builder(IFindHole& find_hole, uint32_t point_symbol);
    prog_spec build_spec(const std::vector<pw_data_point>& points);
private:
    IFindHole& find_hole_;
    uint32_t point_symbol_;
};

#define PROG_SPEC_BUILDER_TEMPLATE template<typename IFindHole>
#define PROG_SPEC_BUILDER          prog_spec_builder<IFindHole>

PROG_SPEC_BUILDER_TEMPLATE PROG_SPEC_BUILDER::prog_spec_builder(IFindHole& find_hole, uint32_t point_symbol)
    : find_hole_(find_hole)
    , point_symbol_(point_symbol) {}

PROG_SPEC_BUILDER_TEMPLATE prog_spec PROG_SPEC_BUILDER::build_spec(const std::vector<pw_data_point>& points) {
    prog_spec spec{.envs = {}, .outputs = {}, .relation = k_prog_relation_equal};
    for (const pw_data_point& point : points) {
        if (find_hole_.find_hole(point.input) != nullptr || find_hole_.find_hole(point.output) != nullptr)
            continue;
        const expr::functor* functor = std::get_if<expr::functor>(&point.input->content);
        const bool tuple = functor != nullptr && functor->id == point_symbol_;
        spec.envs.push_back(tuple ? functor->args : std::vector<const expr*>{point.input});
        spec.outputs.push_back(point.output);
    }
    return spec;
}

#undef PROG_SPEC_BUILDER
#undef PROG_SPEC_BUILDER_TEMPLATE

#endif
