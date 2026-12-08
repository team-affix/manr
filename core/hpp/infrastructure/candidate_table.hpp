#ifndef CANDIDATE_TABLE_HPP
#define CANDIDATE_TABLE_HPP

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "value_objects/function_definition.hpp"

// The candidates proposed for each data set, keyed by the printed data set.
struct candidate_table {
    using candidates_t = std::vector<std::shared_ptr<const function_definition>>;

    candidate_table();
    const candidates_t* find(const std::string& key) const;
    void insert(std::string key, candidates_t candidates);
private:
    using map_t = std::unordered_map<std::string, candidates_t>;

    map_t candidates_;
};

#endif
