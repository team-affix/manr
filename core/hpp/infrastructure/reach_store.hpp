#ifndef REACH_STORE_HPP
#define REACH_STORE_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// The most heat a node can have.
inline constexpr size_t k_core_max_heat = 64;
// The least heat a node can have, which it has when it is listed: only writes near it warm it.
inline constexpr size_t k_core_min_heat = 1;

// What the model reaches, kept as its syntax changes so that no move walks the model: every node of every expression
// it reaches, in one list to draw from; every call of a helper among them; and for each expression how many of those
// calls reach it (its callers), with the helpers listed in the order they came. An expression with no callers has none
// of its nodes listed. Listing is in no order but arrival, and a node leaves by the last one taking its place. For
// every listed node it also keeps its parent (none for a root) and its heat: how likely it is to root a cut, from the
// least to the most.
struct reach_store {
    reach_store();
    size_t get_node_count() const;
    std::pair<expression*, node_id> get_node(size_t index) const;
    bool has_node(node_id id) const;
    void insert_node(expression* e, node_id id);
    void erase_node(node_id id);
    std::optional<node_id> get_parent(node_id id) const;
    void set_parent(node_id id, node_id parent);
    void erase_parent(node_id id);
    size_t get_heat(node_id id) const;
    void set_heat(node_id id, size_t heat);
    size_t get_call_count() const;
    std::pair<expression*, node_id> get_call(size_t index) const;
    void insert_call(expression* e, node_id id);
    void erase_call(node_id id);
    size_t get_callers(const expression* e) const;
    void set_callers(const expression* e, size_t callers, std::shared_ptr<const function_definition> definition);
    const std::vector<std::shared_ptr<const function_definition>>& get_helpers() const;
private:
    using list_t = std::vector<std::pair<expression*, node_id>>;
    using positions_t = std::unordered_map<node_id, size_t>;

    list_t nodes_;
    std::vector<size_t> heats_;
    positions_t node_positions_;
    std::unordered_map<node_id, node_id> parents_;
    list_t calls_;
    positions_t call_positions_;
    std::unordered_map<const expression*, size_t> callers_;
    std::vector<std::shared_ptr<const function_definition>> helpers_;
    std::unordered_map<const expression*, size_t> helper_positions_;
};

#endif
