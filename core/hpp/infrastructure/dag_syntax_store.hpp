#ifndef DAG_SYNTAX_STORE_HPP
#define DAG_SYNTAX_STORE_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>
#include "infrastructure/reach_store.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// What shared syntax keeps so that no move walks the model: for each expression, the node holding each content (no
// two nodes of one expression have the same content); for every listed node, its usages (the edges into it) and its
// heat, how likely it is to root a cut; and every listed node in one list to draw from, in no order but arrival, a node
// leaving by the last one taking its place. A listed node with no usage is freed by whoever wrote it.
struct dag_syntax_store {
    dag_syntax_store();
    std::optional<node_id> find_node(const expression* e, const node& content) const;
    void insert_content(const expression* e, const node& content, node_id id);
    void erase_content(const expression* e, const node& content);
    size_t get_node_count() const;
    std::pair<expression*, node_id> get_node(size_t index) const;
    void insert_node(expression* e, node_id id);
    void erase_node(node_id id);
    const std::set<dag_usage>& get_usages(node_id id) const;
    void insert_usage(node_id id, dag_usage usage);
    void erase_usage(node_id id, dag_usage usage);
    size_t get_heat(node_id id) const;
    void set_heat(node_id id, size_t heat);
    const std::vector<std::shared_ptr<const function_definition>>& get_helpers() const;
private:
    using contents_t = std::map<node, node_id>;
    using list_t = std::vector<std::pair<expression*, node_id>>;

    std::unordered_map<const expression*, contents_t> contents_;
    list_t nodes_;
    std::vector<size_t> heats_;
    std::unordered_map<node_id, size_t> positions_;
    std::unordered_map<node_id, std::set<dag_usage>> usages_;
    std::vector<std::shared_ptr<const function_definition>> helpers_;
};

#endif
