#ifndef POLY_SAMPLE_CONVERTER_HPP
#define POLY_SAMPLE_CONVERTER_HPP

#include <cstdint>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/poly_sample.hpp"
#include "value_objects/pw_data_point.hpp"

// Interns each sample as a data point: the input as the tuple `point(v1, ..., vk)` of literals, the output as a
// literal. `poly_sample_finder` reads them back.
template<typename IMakeLiteral, typename IMakeFunctor>
struct poly_sample_converter {
    poly_sample_converter(IMakeLiteral& make_literal,
                          IMakeFunctor& make_functor,
                          uint32_t point_symbol);
    std::vector<pw_data_point> convert(const std::vector<poly_sample>& samples);
private:
    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    uint32_t point_symbol_;
};

#define POLY_SAMPLE_CONVERTER_TEMPLATE template<typename IMakeLiteral, typename IMakeFunctor>
#define POLY_SAMPLE_CONVERTER          poly_sample_converter<IMakeLiteral, IMakeFunctor>

POLY_SAMPLE_CONVERTER_TEMPLATE POLY_SAMPLE_CONVERTER::poly_sample_converter(
    IMakeLiteral& make_literal,
    IMakeFunctor& make_functor,
    uint32_t point_symbol)
    : make_literal_(make_literal)
    , make_functor_(make_functor)
    , point_symbol_(point_symbol) {}

POLY_SAMPLE_CONVERTER_TEMPLATE std::vector<pw_data_point> POLY_SAMPLE_CONVERTER::convert(
    const std::vector<poly_sample>& samples) {
    std::vector<pw_data_point> points;
    points.reserve(samples.size());
    for (const poly_sample& sample : samples) {
        std::vector<const expr*> coordinates;
        coordinates.reserve(sample.inputs.size());
        for (const integer& input : sample.inputs)
            coordinates.push_back(make_literal_.make_literal(input));
        points.push_back(pw_data_point{
            .input = make_functor_.make_functor(point_symbol_, coordinates),
            .output = make_literal_.make_literal(sample.output)});
    }
    return points;
}

#undef POLY_SAMPLE_CONVERTER
#undef POLY_SAMPLE_CONVERTER_TEMPLATE

#endif
