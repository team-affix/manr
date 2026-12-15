#ifndef SAMPLE_HPP
#define SAMPLE_HPP

#include <compare>
#include <vector>

// One row of the data a model must fit: input bits, and the output bits they must give, one per root of the model.
// Whatever the data was, the user turned it into bits before modeling.
struct sample {
    std::vector<bool> inputs;
    std::vector<bool> outputs;
    auto operator<=>(const sample&) const = default;
};

#endif
