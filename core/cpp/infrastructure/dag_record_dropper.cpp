#include "infrastructure/dag_record_dropper.hpp"
#include <utility>

std::vector<record> dag_record_dropper::drop_records(evaluation& dropped_from,
                                                     const std::vector<node_id>& freed) const {
    std::vector<record> taken;
    taken.reserve(freed.size());
    for (const node_id gone : freed) {
        dropped_from.owners.erase(gone);
        taken.push_back(std::move(dropped_from.records.extract(gone).mapped()));
    }
    return taken;
}
