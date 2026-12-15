#ifndef EVALUATION_HPP
#define EVALUATION_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

struct evaluation;

// What one node did in one evaluation: the bit it gave, the steps charged at the node itself, and the evaluations
// made there, which it owns. The steps inside those evaluations are theirs: a record's total is counted. Moves
// only. It shares this file with `evaluation` because each holds the other.
struct record {
    bool output;
    size_t steps;
    std::vector<std::unique_ptr<evaluation>> evaluations;
};

// One run of an expression on arguments: a record for every node, and the nodes whose records own evaluations (the
// calls of a helper), so what was evaluated under it is reached without visiting every record. It keeps its expression
// alive. Records move only, so neither type has an `operator<=>`.
struct evaluation {
    std::shared_ptr<const ::expression> expression;
    std::vector<bool> arguments;
    std::map<node_id, record> records;
    std::set<node_id> owners;
};

#endif
