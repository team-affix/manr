#ifndef POLY_SAMPLE_FINDER_HPP
#define POLY_SAMPLE_FINDER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/poly_sample.hpp"
#include "value_objects/pw_data_point.hpp"

// Reads back the samples `poly_sample_converter` interns: the data points whose input is the tuple
// `point(v1, ..., vk)` of `arity` literals and whose output is a literal. Any other point is skipped.
template<typename IFindLiteralValue>
struct poly_sample_finder {
    poly_sample_finder(IFindLiteralValue& find_literal_value, uint32_t point_symbol, size_t arity);
    std::vector<poly_sample> find_samples(const std::vector<pw_data_point>& points);
private:
    IFindLiteralValue& find_literal_value_;
    uint32_t point_symbol_;
    size_t arity_;
};

#define POLY_SAMPLE_FINDER_TEMPLATE template<typename IFindLiteralValue>
#define POLY_SAMPLE_FINDER          poly_sample_finder<IFindLiteralValue>

POLY_SAMPLE_FINDER_TEMPLATE POLY_SAMPLE_FINDER::poly_sample_finder(IFindLiteralValue& find_literal_value,
                                                                   uint32_t point_symbol,
                                                                   size_t arity)
    : find_literal_value_(find_literal_value)
    , point_symbol_(point_symbol)
    , arity_(arity) {}

POLY_SAMPLE_FINDER_TEMPLATE std::vector<poly_sample> POLY_SAMPLE_FINDER::find_samples(
    const std::vector<pw_data_point>& points) {
    std::vector<poly_sample> samples;
    samples.reserve(points.size());
    for (const pw_data_point& point : points) {
        const expr::functor* tuple = std::get_if<expr::functor>(&point.input->content);
        if (tuple == nullptr || tuple->id != point_symbol_ || tuple->args.size() != arity_)
            continue;
        const std::optional<integer> output = find_literal_value_.find_value(point.output);
        if (!output.has_value())
            continue;
        poly_sample sample{.inputs = {}, .output = output.value()};
        for (const expr* coordinate : tuple->args) {
            const std::optional<integer> value = find_literal_value_.find_value(coordinate);
            if (!value.has_value())
                break;
            sample.inputs.push_back(value.value());
        }
        if (sample.inputs.size() != arity_)
            continue;
        samples.push_back(std::move(sample));
    }
    return samples;
}

#undef POLY_SAMPLE_FINDER
#undef POLY_SAMPLE_FINDER_TEMPLATE

#endif
