#ifndef DAG_INPUT_READER_HPP
#define DAG_INPUT_READER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

// Reads the content of each input of a cut of shared syntax, in the order of its signature: each edge's, then, if the
// cut reads the arguments, a param of the expression for each. Interning one gives the input's node, or, for a param
// the expression no longer holds, a new one.
struct dag_input_reader {
    std::vector<node> read_inputs(const expression& e, const cut_region& region) const;
};

#endif
