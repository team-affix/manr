#ifndef TERM_BANK_TABLE_HPP
#define TERM_BANK_TABLE_HPP

#include <string>
#include <unordered_map>
#include <vector>
#include "value_objects/banked_term.hpp"

// The terms enumerated over each set of inputs, keyed by the printed inputs.
struct term_bank_table {
    using terms_t = std::vector<banked_term>;

    term_bank_table();
    const terms_t* find(const std::string& key) const;
    const terms_t& insert(std::string key, terms_t terms);
private:
    using map_t = std::unordered_map<std::string, terms_t>;

    map_t banks_;
};

#endif
