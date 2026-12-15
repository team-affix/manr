#include "infrastructure/fingerprint_finder.hpp"

#include <algorithm>
#include <limits>
#include <tuple>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"

fingerprint_finder::fingerprint_finder(size_t max_inputs)
    : max_inputs_(max_inputs) {}

std::optional<fingerprint> fingerprint_finder::find_fingerprint(const function_definition& definition) const {
    const size_t input_count = definition.parameter_count;
    if (input_count == 0 || input_count > max_inputs_) return std::nullopt;
    const size_t assignment_count = size_t{1} << input_count;
    std::vector<bool> outputs;
    for (size_t assignment = 0; assignment < assignment_count; ++assignment) {
        std::vector<bool> arguments;
        for (size_t input = 0; input < input_count; ++input)
            arguments.push_back(((assignment >> input) & 1) == 1);
        record scratch{.output = false, .steps = 0, .evaluations = {}};
        size_t remaining_steps = std::numeric_limits<size_t>::max();
        try {
            outputs.push_back(definition.callable(scratch, remaining_steps, arguments));
        } catch (const evaluation_failure&) {
            return std::nullopt;
        }
    }
    std::vector<std::tuple<size_t, size_t, size_t>> bearings;
    for (size_t input = 0; input < input_count; ++input) {
        size_t true_where_true = 0;
        size_t flips = 0;
        for (size_t assignment = 0; assignment < assignment_count; ++assignment) {
            const bool input_true = ((assignment >> input) & 1) == 1;
            if (input_true && outputs[assignment]) ++true_where_true;
            if (outputs[assignment] != outputs[assignment ^ (size_t{1} << input)]) ++flips;
        }
        if (flips == 0) continue;
        bearings.emplace_back(true_where_true, flips, input);
    }
    if (bearings.empty()) return std::nullopt;
    std::sort(bearings.begin(), bearings.end());
    fingerprint found{.table = {}, .order = {}};
    for (const auto& [true_where_true, flips, input] : bearings)
        found.order.push_back(input);
    const size_t place_count = size_t{1} << found.order.size();
    for (size_t place = 0; place < place_count; ++place) {
        size_t assignment = 0;
        for (size_t position = 0; position < found.order.size(); ++position)
            if (((place >> position) & 1) == 1) assignment |= size_t{1} << found.order[position];
        found.table.push_back(outputs[assignment]);
    }
    return found;
}
