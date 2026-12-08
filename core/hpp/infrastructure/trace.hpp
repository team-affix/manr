#ifndef TRACE_HPP
#define TRACE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The trace: the record of the model's call on each example, which owns everything evaluated under it, and the step
// budget each of those records has.
struct trace {
    trace();
    size_t get_budget() const;
    void set_budget(size_t budget);
    std::vector<record>& get_records();
    void set_records(std::vector<record> records);
private:
    size_t budget_;
    std::vector<record> records_;
};

#endif
