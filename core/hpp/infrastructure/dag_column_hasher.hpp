#ifndef DAG_COLUMN_HASHER_HPP
#define DAG_COLUMN_HASHER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"

// Hashes a node's bits in every evaluation of its expression, in any order of the evaluations: each evaluation's bits
// are hashed with the evaluation's address and the hashes summed, so two nodes with equal bits in every evaluation hash
// alike.
struct dag_column_hasher {
    size_t hash_columns(node_id id, const std::vector<evaluation*>& evaluations) const;
};

#endif
