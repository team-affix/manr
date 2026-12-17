#ifndef DAG_RECORD_REPLACER_HPP
#define DAG_RECORD_REPLACER_HPP

#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"

// Replaces records in one evaluation of an expression of shared syntax, after a candidate's body was interned into
// it: the records of the freed nodes are taken out, and each node the body created gets the record its body node had
// in the candidate's call, which is then dropped with whatever else it holds. The taken records are returned in the
// order freed, with everything they own.
struct dag_record_replacer {
    std::vector<record> replace_records(evaluation& replaced, const std::vector<node_id>& freed,
                                        const std::vector<std::pair<node_id, node_id>>& created,
                                        record call) const;
};

#endif
