#ifndef CANDIDATE_CHOOSER_HPP
#define CANDIDATE_CHOOSER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "debug_assert.hpp"

// Chooses one of some candidates at random, each as likely as the inverse of its size (its expression's nodes): a
// smaller candidate is likelier, a larger one still has its chance. There must be one at least.
template<typename IDraw>
struct candidate_chooser {
    candidate_chooser(IDraw& draw);
    std::shared_ptr<const function_definition> choose_candidate(
        const std::vector<std::shared_ptr<const function_definition>>& candidates);
private:
    // A multiple of every size up to 16, so small sizes weigh exactly their inverse.
    static constexpr size_t k_weight_scale = 720720;

    IDraw& draw_;
};

#define CANDIDATE_CHOOSER_TEMPLATE template<typename IDraw>
#define CANDIDATE_CHOOSER candidate_chooser<IDraw>

CANDIDATE_CHOOSER_TEMPLATE
CANDIDATE_CHOOSER::candidate_chooser(IDraw& draw)
    : draw_(draw) {}

CANDIDATE_CHOOSER_TEMPLATE
std::shared_ptr<const function_definition> CANDIDATE_CHOOSER::choose_candidate(
    const std::vector<std::shared_ptr<const function_definition>>& candidates) {
    DEBUG_ASSERT(!candidates.empty());
    std::vector<size_t> weights;
    size_t total = 0;
    for (const std::shared_ptr<const function_definition>& candidate : candidates) {
        const size_t size = candidate->expression->nodes.size();
        const size_t weight = size == 0 ? k_weight_scale : k_weight_scale / size + 1;
        weights.push_back(weight);
        total += weight;
    }
    size_t drawn = draw_.draw(total);
    for (size_t index = 0; index < candidates.size(); ++index) {
        if (drawn < weights[index]) return candidates[index];
        drawn -= weights[index];
    }
    return candidates.back();
}

#undef CANDIDATE_CHOOSER_TEMPLATE
#undef CANDIDATE_CHOOSER

#endif
