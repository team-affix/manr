#ifndef MENTION_DETECTOR_HPP
#define MENTION_DETECTOR_HPP

#include <unordered_set>
#include <variant>
#include "infrastructure/body.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

// Detects whether a definition reaches a body: the body is its own, or that of a definition its syntax calls or
// references, and so on down. Used to refuse a replacement that would make a body reach itself.
template<typename IGetBody>
struct mention_detector {
    mention_detector(IGetBody& get_body);
    bool detect_mention(const function_definition& from, const body* target) const;
private:
    using set_t = std::unordered_set<const function_definition*>;

    bool visit_definition(const function_definition& visited, const body* target, set_t& seen) const;

    IGetBody& get_body_;
};

#define MENTION_DETECTOR_TEMPLATE template<typename IGetBody>
#define MENTION_DETECTOR mention_detector<IGetBody>

MENTION_DETECTOR_TEMPLATE
MENTION_DETECTOR::mention_detector(IGetBody& get_body)
    : get_body_(get_body) {}

MENTION_DETECTOR_TEMPLATE
bool MENTION_DETECTOR::detect_mention(const function_definition& from, const body* target) const {
    set_t seen;
    return visit_definition(from, target, seen);
}

MENTION_DETECTOR_TEMPLATE
bool MENTION_DETECTOR::visit_definition(const function_definition& visited, const body* target, set_t& seen) const {
    const bool first_visit = seen.insert(&visited).second;
    if (!first_visit) return false;
    const body* const syntax = get_body_.get(&visited);
    if (syntax == nullptr) return false;
    if (syntax == target) return true;
    for (const auto& [id, mentioning] : syntax->get_nodes()) {
        const node::call* call = std::get_if<node::call>(&mentioning.content);
        const node::reference* reference = std::get_if<node::reference>(&mentioning.content);
        if (call != nullptr && visit_definition(*call->definition, target, seen)) return true;
        if (reference != nullptr && visit_definition(*reference->definition, target, seen)) return true;
    }
    return false;
}

#undef MENTION_DETECTOR_TEMPLATE
#undef MENTION_DETECTOR

#endif
