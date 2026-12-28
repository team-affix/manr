#ifndef DAG_COLUMN_STORE_HPP
#define DAG_COLUMN_STORE_HPP

#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// The nodes of one expression of shared syntax, the keyed one, by the hash of their bits in every evaluation of it, so
// that nodes that may be equal are found without walking: for each hash, the nodes with it, and for each keyed node,
// its hash. Nodes of other expressions are not kept.
struct dag_column_store {
    dag_column_store();
    const expression* get_keyed() const;
    void set_keyed(const expression* keyed);
    const std::unordered_set<node_id>& get_nodes(size_t hash) const;
    void insert_column(node_id id, size_t hash);
    void erase_column(node_id id);
    size_t get_column_count() const;
    void clear();
private:
    const expression* keyed_;
    std::unordered_map<size_t, std::unordered_set<node_id>> nodes_;
    std::unordered_map<node_id, size_t> hashes_;
    std::unordered_set<node_id> none_;
};

#endif
