#include "infrastructure/dag_record_replacer.hpp"
#include <memory>
#include "debug_assert.hpp"

std::vector<record> dag_record_replacer::replace_records(evaluation& replaced, const std::vector<node_id>& freed,
                                                         const std::vector<std::pair<node_id, node_id>>& created,
                                                         record call) const {
    std::vector<record> taken;
    taken.reserve(freed.size());
    for (const node_id gone : freed) {
        replaced.owners.erase(gone);
        taken.push_back(std::move(replaced.records.extract(gone).mapped()));
    }
    DEBUG_ASSERT(call.evaluations.size() == 1);
    evaluation& body = *call.evaluations.front();
    for (const auto& [body_node, made] : created) {
        record moved = std::move(body.records.extract(body_node).mapped());
        if (!moved.evaluations.empty()) replaced.owners.insert(made);
        replaced.records.emplace(made, std::move(moved));
    }
    return taken;
}
