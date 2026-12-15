#include "infrastructure/evaluation_finder.hpp"

std::vector<evaluation*> evaluation_finder::find_evaluations(record& from, const expression* searched,
                                                             const std::vector<node_id>& skipped) const {
    std::vector<evaluation*> evaluations;
    visit_record(from, searched, set_t(skipped.begin(), skipped.end()), evaluations);
    return evaluations;
}

void evaluation_finder::visit_record(record& visited, const expression* searched, const set_t& skipped,
                                     std::vector<evaluation*>& evaluations) const {
    for (const std::unique_ptr<evaluation>& owned : visited.evaluations) {
        if (owned->expression.get() == searched) evaluations.push_back(owned.get());
        for (const node_id owner : owned->owners) {
            if (skipped.contains(owner)) continue;
            visit_record(owned->records.at(owner), searched, skipped, evaluations);
        }
    }
}
