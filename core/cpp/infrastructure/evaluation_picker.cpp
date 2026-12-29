#include "infrastructure/evaluation_picker.hpp"

evaluation_picker::evaluation_picker() {}

std::vector<evaluation*> evaluation_picker::pick_evaluations(
    const std::vector<std::pair<evaluation*, record*>>& listed) const {
    std::vector<evaluation*> evaluations;
    evaluations.reserve(listed.size());
    for (const auto& [found, root] : listed)
        evaluations.push_back(found);
    return evaluations;
}
