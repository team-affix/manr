#ifndef DAG_INPUT_READER_HPP
#define DAG_INPUT_READER_HPP

#include <vector>
#include "value_objects/cut_region.hpp"
#include "value_objects/dag_input.hpp"
#include "value_objects/expression.hpp"

// Reads what each input of a cut of shared syntax stands for, in the order of its signature: each edge's node, then,
// if the cut reads the arguments, for each a param node of the cut's interior that reads it, the first such, which a
// candidate then shares, or a new param where the interior has none.
struct dag_input_reader {
    std::vector<dag_input> read_inputs(const expression& e, const cut_region& region) const;
};

#endif
