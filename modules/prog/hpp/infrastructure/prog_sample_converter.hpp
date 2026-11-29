#ifndef PROG_SAMPLE_CONVERTER_HPP
#define PROG_SAMPLE_CONVERTER_HPP

#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/prog_sample.hpp"
#include "value_objects/pw_data_point.hpp"

// Interns each sample as a data point: its input and its output parsed from text (`prog_value_parser`'s form), in
// that order.
template<typename IParse>
struct prog_sample_converter {
    prog_sample_converter(IParse& parse);
    std::vector<pw_data_point> convert(const std::vector<prog_sample>& samples);
private:
    IParse& parse_;
};

#define PROG_SAMPLE_CONVERTER_TEMPLATE template<typename IParse>
#define PROG_SAMPLE_CONVERTER          prog_sample_converter<IParse>

PROG_SAMPLE_CONVERTER_TEMPLATE PROG_SAMPLE_CONVERTER::prog_sample_converter(IParse& parse)
    : parse_(parse) {}

PROG_SAMPLE_CONVERTER_TEMPLATE std::vector<pw_data_point> PROG_SAMPLE_CONVERTER::convert(
    const std::vector<prog_sample>& samples) {
    std::vector<pw_data_point> points;
    points.reserve(samples.size());
    for (const prog_sample& sample : samples) {
        const expr* input = parse_.parse(sample.input);
        const expr* output = parse_.parse(sample.output);
        points.push_back(pw_data_point{.input = input, .output = output});
    }
    return points;
}

#undef PROG_SAMPLE_CONVERTER
#undef PROG_SAMPLE_CONVERTER_TEMPLATE

#endif
