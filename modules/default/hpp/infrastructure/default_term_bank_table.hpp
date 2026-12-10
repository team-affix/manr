#ifndef DEFAULT_TERM_BANK_TABLE_HPP
#define DEFAULT_TERM_BANK_TABLE_HPP

#include <cstddef>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"

// The most terms the table holds, unless the caller says otherwise.
inline constexpr size_t k_default_default_max_banked_terms = 100000;

// The terms enumerated over each set of inputs, keyed by the printed inputs, holding at most so many terms: the
// banks found or inserted least recently are dropped first.
struct default_term_bank_table {
    using terms_t = std::shared_ptr<const std::vector<default_banked_term>>;

    default_term_bank_table(size_t max_banked_terms = k_default_default_max_banked_terms);
    terms_t find(const std::string& key);
    void insert(std::string key, terms_t terms);
private:
    using list_t = std::list<std::string>;
    using map_t = std::unordered_map<std::string, std::pair<terms_t, list_t::iterator>>;

    map_t banks_;
    list_t used_;
    size_t banked_terms_;
    size_t max_banked_terms_;
};

#endif
