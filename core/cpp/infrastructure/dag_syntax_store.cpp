#include "infrastructure/dag_syntax_store.hpp"
#include "debug_assert.hpp"

dag_syntax_store::dag_syntax_store()
    : contents_()
    , nodes_()
    , heats_()
    , positions_()
    , usages_()
    , calls_()
    , call_positions_()
    , callers_()
    , helpers_()
    , helper_positions_() {}

std::optional<node_id> dag_syntax_store::find_node(const expression* e, const node& content) const {
    const auto contents = contents_.find(e);
    if (contents == contents_.end()) return std::nullopt;
    const auto found = contents->second.find(content);
    if (found == contents->second.end()) return std::nullopt;
    return found->second;
}

void dag_syntax_store::insert_content(const expression* e, const node& content, node_id id) {
    const bool inserted = contents_[e].emplace(content, id).second;
    DEBUG_ASSERT(inserted);
}

// An expression left with no content is forgotten, so that another one made later at its address starts afresh.
void dag_syntax_store::erase_content(const expression* e, const node& content) {
    contents_t& contents = contents_.at(e);
    const size_t erased = contents.erase(content);
    DEBUG_ASSERT(erased == 1);
    if (contents.empty()) contents_.erase(e);
}

size_t dag_syntax_store::get_node_count() const {
    return nodes_.size();
}

std::pair<expression*, node_id> dag_syntax_store::get_node(size_t index) const {
    return nodes_.at(index);
}

bool dag_syntax_store::has_node(node_id id) const {
    return positions_.contains(id);
}

void dag_syntax_store::insert_node(expression* e, node_id id) {
    DEBUG_ASSERT(!positions_.contains(id));
    positions_.emplace(id, nodes_.size());
    nodes_.emplace_back(e, id);
    heats_.push_back(k_core_min_heat);
    usages_.emplace(id, std::set<dag_usage>());
}

void dag_syntax_store::erase_node(node_id id) {
    DEBUG_ASSERT(usages_.at(id).empty());
    const size_t position = positions_.at(id);
    nodes_[position] = nodes_.back();
    heats_[position] = heats_.back();
    positions_[nodes_[position].second] = position;
    nodes_.pop_back();
    heats_.pop_back();
    positions_.erase(id);
    usages_.erase(id);
}

const std::set<dag_usage>& dag_syntax_store::get_usages(node_id id) const {
    return usages_.at(id);
}

void dag_syntax_store::insert_usage(node_id id, dag_usage usage) {
    const bool inserted = usages_.at(id).insert(usage).second;
    DEBUG_ASSERT(inserted);
}

void dag_syntax_store::erase_usage(node_id id, dag_usage usage) {
    const size_t erased = usages_.at(id).erase(usage);
    DEBUG_ASSERT(erased == 1);
}

size_t dag_syntax_store::get_heat(node_id id) const {
    return heats_[positions_.at(id)];
}

void dag_syntax_store::set_heat(node_id id, size_t heat) {
    DEBUG_ASSERT(heat >= k_core_min_heat && heat <= k_core_max_heat);
    heats_[positions_.at(id)] = heat;
}

size_t dag_syntax_store::get_call_count() const {
    return calls_.size();
}

std::pair<expression*, node_id> dag_syntax_store::get_call(size_t index) const {
    return calls_.at(index);
}

void dag_syntax_store::insert_call(expression* e, node_id id) {
    DEBUG_ASSERT(!call_positions_.contains(id));
    call_positions_.emplace(id, calls_.size());
    calls_.emplace_back(e, id);
}

void dag_syntax_store::erase_call(node_id id) {
    const size_t position = call_positions_.at(id);
    calls_[position] = calls_.back();
    call_positions_[calls_[position].second] = position;
    calls_.pop_back();
    call_positions_.erase(id);
}

size_t dag_syntax_store::get_callers(const expression* e) const {
    const auto found = callers_.find(e);
    return found == callers_.end() ? 0 : found->second;
}

// A helper is listed while it has callers; the model, set with no definition, never is.
void dag_syntax_store::set_callers(const expression* e, size_t callers,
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

const std::vector<std::shared_ptr<const function_definition>>& dag_syntax_store::get_helpers() const {
    return helpers_;
}
