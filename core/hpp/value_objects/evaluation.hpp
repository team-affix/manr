#ifndef EVALUATION_HPP
#define EVALUATION_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

struct evaluation;

// What one node did in one evaluation, on all of its rows at once: the bit it gave on each row, the steps charged at
// the node itself on each row, and the evaluations made there, which it owns. A step is charged against every row
// of its evaluation at once, so a node's steps are the same on each; the steps inside those evaluations are theirs:
// a record's total is counted.
// Moves only. It shares this file with `evaluation` because each holds the other.
struct record {
    bit_column outputs;
    size_t steps;
    std::vector<std::unique_ptr<evaluation>> evaluations;
};

// One run of an expression on many rows of arguments at once, one column per parameter: a record for every node, and
// the nodes whose records own evaluations (the calls of a helper), so what was evaluated under it is reached without
// visiting every record. A call of a helper evaluates it on every row of the caller's evaluation, unless its callable
// chooses rows (a function picked per row), so an evaluation has at most as many rows as the one it is under. It
// keeps its expression alive. Records move only, so neither type has an `operator<=>`.
struct evaluation {
    std::shared_ptr<const ::expression> expression;
    columns arguments;
    std::map<node_id, record> records;
    std::set<node_id> owners;
};

#endif
