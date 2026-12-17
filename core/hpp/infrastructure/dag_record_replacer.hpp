#ifndef DAG_RECORD_REPLACER_HPP
#define DAG_RECORD_REPLACER_HPP

#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Replaces records in one evaluation of an expression of shared syntax, after a body was interned into it: the
// records of the freed nodes are dropped, and each node the body created gets the record its body node had in the
// call's evaluation of the body, which is then dropped with whatever else it holds. The dropped records are returned
// in the order freed, with everything they own.
template<typename IDropRecords>
struct dag_record_replacer {
    dag_record_replacer(IDropRecords& drop_records);
    std::vector<record> replace_records(evaluation& replaced, const std::vector<node_id>& freed,
                                        const std::vector<std::pair<node_id, node_id>>& created,
                                        record call) const;
private:
    IDropRecords& drop_records_;
};

#define DAG_RECORD_REPLACER_TEMPLATE template<typename IDropRecords>
#define DAG_RECORD_REPLACER dag_record_replacer<IDropRecords>

DAG_RECORD_REPLACER_TEMPLATE
DAG_RECORD_REPLACER::dag_record_replacer(IDropRecords& drop_records)
    : drop_records_(drop_records) {}

DAG_RECORD_REPLACER_TEMPLATE
std::vector<record> DAG_RECORD_REPLACER::replace_records(evaluation& replaced, const std::vector<node_id>& freed,
                                                         const std::vector<std::pair<node_id, node_id>>& created,
                                                         record call) const {
    std::vector<record> taken = drop_records_.drop_records(replaced, freed);
    DEBUG_ASSERT(call.evaluations.size() == 1);
    evaluation& body = *call.evaluations.front();
    for (const auto& [body_node, made] : created) {
        record moved = std::move(body.records.extract(body_node).mapped());
        if (!moved.evaluations.empty()) replaced.owners.insert(made);
        replaced.records.emplace(made, std::move(moved));
    }
    return taken;
}

#undef DAG_RECORD_REPLACER_TEMPLATE
#undef DAG_RECORD_REPLACER

#endif
