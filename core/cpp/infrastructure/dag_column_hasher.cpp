#include "infrastructure/dag_column_hasher.hpp"
#include <functional>

size_t dag_column_hasher::hash_columns(node_id id, const std::vector<evaluation*>& evaluations) const {
    size_t hash = 0;
    for (const evaluation* const hashed : evaluations) {
        const size_t bits = std::hash<std::vector<bool>>()(hashed->records.at(id).outputs);
        const size_t place = std::hash<const evaluation*>()(hashed);
        hash += bits ^ (place + 0x9e3779b97f4a7c15ULL + (bits << 6) + (bits >> 2));
    }
    return hash;
}
