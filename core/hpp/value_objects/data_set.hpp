#ifndef DATA_SET_HPP
#define DATA_SET_HPP

#include <any>
#include <typeindex>
#include <vector>

// The seam between reduction and synthesis: rows of input values and the output each must give, with the type of every
// input column and of the output. The data `D` and a cut's seen inputs have this one shape. Holds values, which compare
// only through the type table, so it has no `operator<=>`.
struct data_set {
    std::vector<std::type_index> input_types;
    std::type_index output_type;
    std::vector<std::vector<std::any>> inputs;
    std::vector<std::any> outputs;
};

#endif
