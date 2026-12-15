#ifndef EVALUATION_FINDER_HPP
#define EVALUATION_FINDER_HPP

#include <unordered_set>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Finds the evaluations of an expression under a record, outer ones first, without looking under the records of the
// `skipped` nodes: a write that takes those records out must neither read nor change what was evaluated there. Node
// IDs are unique across expressions, so the nodes alone name the records. Only the records an evaluation lists as
// owners are visited, so the cost is that of the evaluations found and passed through, not of every record.
struct evaluation_finder {
    std::vector<evaluation*> find_evaluations(record& from, const expression* searched,
                                              const std::vector<node_id>& skipped) const;
private:
    using set_t = std::unordered_set<node_id>;

    void visit_record(record& visited, const expression* searched, const set_t& skipped,
                      std::vector<evaluation*>& evaluations) const;
};

#endif
