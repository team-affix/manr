#include "infrastructure/reach_store.hpp"

#include "debug_assert.hpp"

reach_store::reach_store()
    : nodes_()
    , heats_()
    , node_positions_()
    , parents_()
    , calls_()
    , call_positions_()
    , callers_()
    , helpers_()
    , helper_positions_() {}

size_t reach_store::get_node_count() const {
    return nodes_.size();
}

std::pair<expression*, node_id> reach_store::get_node(size_t index) const {
    return nodes_.at(index);
}

bool reach_store::has_node(node_id id) const {
    return node_positions_.contains(id);
}

void reach_store::insert_node(expression* e, node_id id) {
    DEBUG_ASSERT(!node_positions_.contains(id));
    node_positions_.emplace(id, nodes_.size());
    nodes_.emplace_back(e, id);
    heats_.push_back(k_core_min_heat);
}

void reach_store::erase_node(node_id id) {
    const size_t position = node_positions_.at(id);
    nodes_[position] = nodes_.back();
    heats_[position] = heats_.back();
    node_positions_[nodes_[position].second] = position;
    nodes_.pop_back();
    heats_.pop_back();
    node_positions_.erase(id);
}

std::optional<node_id> reach_store::get_parent(node_id id) const {
    const auto found = parents_.find(id);
    if (found == parents_.end()) return std::nullopt;
    return found->second;
}

void reach_store::set_parent(node_id id, node_id parent) {
    parents_[id] = parent;
}

void reach_store::erase_parent(node_id id) {
    parents_.erase(id);
}

size_t reach_store::get_heat(node_id id) const {
    return heats_[node_positions_.at(id)];
}

void reach_store::set_heat(node_id id, size_t heat) {
    DEBUG_ASSERT(heat >= k_core_min_heat && heat <= k_core_max_heat);
    heats_[node_positions_.at(id)] = heat;
}

size_t reach_store::get_call_count() const {
    return calls_.size();
}

std::pair<expression*, node_id> reach_store::get_call(size_t index) const {
    return calls_.at(index);
}

void reach_store::insert_call(expression* e, node_id id) {
    DEBUG_ASSERT(!call_positions_.contains(id));
    call_positions_.emplace(id, calls_.size());
    calls_.emplace_back(e, id);
}

void reach_store::erase_call(node_id id) {
    const size_t position = call_positions_.at(id);
    calls_[position] = calls_.back();
    call_positions_[calls_[position].second] = position;
    calls_.pop_back();
    call_positions_.erase(id);
}

size_t reach_store::get_callers(const expression* e) const {
    const auto found = callers_.find(e);
    return found == callers_.end() ? 0 : found->second;
}

// A helper is listed while it has callers; the model, set with no definition, never is.
void reach_store::set_callers(const expression* e, size_t callers,
                              std::shared_ptr<const function_definition> definition) {
    if (callers == 0) callers_.erase(e);
    else callers_[e] = callers;
    const bool listed = helper_positions_.contains(e);
    const bool to_list = callers > 0 && definition != nullptr;
    if (to_list && !listed) {
        helper_positions_.emplace(e, helpers_.size());
        helpers_.push_back(std::move(definition));
        return;
    }
    if (to_list || !listed) return;
    const size_t position = helper_positions_.at(e);
    helpers_[position] = helpers_.back();
    helper_positions_[helpers_[position]->expression.get()] = position;
    helpers_.pop_back();
    helper_positions_.erase(e);
}

const std::vector<std::shared_ptr<const function_definition>>& reach_store::get_helpers() const {
    return helpers_;
}
