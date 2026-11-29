#ifndef SEARCH_RECORD_HPP
#define SEARCH_RECORD_HPP

#include <cstddef>
#include <unordered_map>
#include "value_objects/expr.hpp"

// What a search has reached: the cheapest expression and its cost, the expression each reached expression was first
// rewritten from (nullptr for the initial one), and the steps taken.
struct search_record {
    search_record();
    void set_best(const expr* e, size_t cost);
    const expr* best() const;
    size_t best_cost() const;
    void set_parent(const expr* child, const expr* parent);
    bool reached(const expr* e) const;
    const expr* parent(const expr* e) const;
    void count_step();
    size_t steps() const;
private:
    const expr* best_;
    size_t best_cost_;
    std::unordered_map<const expr*, const expr*> parents_;
    size_t steps_;
};

#endif
