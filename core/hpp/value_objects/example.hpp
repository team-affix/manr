#ifndef EXAMPLE_HPP
#define EXAMPLE_HPP

#include <any>
#include <vector>

// One row of a data set: inputs, and the output they must give. A data set is a vector of these; it is all that
// passes between reduction and synthesis. Values are opaque here, so it has no `operator<=>`.
struct example {
    std::vector<std::any> inputs;
    std::any output;
};

#endif
