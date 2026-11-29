#ifndef POLY_REDUCE_RUNTIME_HPP
#define POLY_REDUCE_RUNTIME_HPP

#include <cstddef>
#include <string>
#include <vector>
#include "composition/poly_reduce_manifest.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/poly_limits.hpp"

// Pull loop: call `next()` until it returns false (or until satisfied), reading `best()` along the way. The problem
// is infix polynomial text, and results print as infix polynomials.
struct poly_reduce_runtime {
    poly_reduce_runtime(const std::string& problem,
                        const poly_limits& limits,
                        size_t frontier_capacity);
    bool next();
    std::string initial() const;
    std::string best() const;
    size_t best_cost() const;
    size_t rewrites() const;
    std::vector<std::string> derivation() const;
private:
    std::string print(const expr* e) const;
    poly_reduce_manifest manifest_;
};

#endif
