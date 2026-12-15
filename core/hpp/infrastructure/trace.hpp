#ifndef TRACE_HPP
#define TRACE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The trace: the record of the model's call on each example, which owns everything evaluated under it, the step
// budget each of those records has, and the steps each takes in all, kept up to date by every write so that no
// write counts them afresh.
struct trace {
    trace();
    size_t get_budget() const;
    void set_budget(size_t budget);
    std::vector<record>& get_records();
    void set_records(std::vector<record> records, std::vector<size_t> steps);
    size_t get_steps(const record& root) const;
    void set_steps(const record& root, size_t steps);
private:
    size_t budget_;
    std::vector<record> records_;
    std::vector<size_t> steps_;
};

#endif
