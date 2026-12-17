#ifndef DAG_RECORD_DROPPER_HPP
#define DAG_RECORD_DROPPER_HPP

#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"

// Takes the records of freed nodes out of one evaluation of an expression of shared syntax, and the nodes out of its
// owners. The taken records are returned in the order freed, with everything they own.
struct dag_record_dropper {
    std::vector<record> drop_records(evaluation& dropped_from, const std::vector<node_id>& freed) const;
};

#endif
