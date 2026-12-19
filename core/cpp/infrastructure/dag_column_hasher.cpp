#include "infrastructure/dag_column_hasher.hpp"
#include <cstdint>
#include <functional>

size_t dag_column_hasher::hash_columns(node_id id, const std::vector<evaluation*>& evaluations) const {
    size_t hash = 0;
    for (const evaluation* const hashed : evaluations) {
        const size_t bits = hash_column(hashed->records.at(id).outputs);
        const size_t place = std::hash<const evaluation*>()(hashed);
        hash += bits ^ (place + 0x9e3779b97f4a7c15ULL + (bits << 6) + (bits >> 2));
    }
    return hash;
}

// Mixes every word of a column, and its row count, into one hash.
size_t dag_column_hasher::hash_column(const bit_column& hashed) {
    size_t hash = std::hash<size_t>()(hashed.row_count);
    for (const uint64_t word : hashed.words)
        hash ^= std::hash<uint64_t>()(word) + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    return hash;
}
