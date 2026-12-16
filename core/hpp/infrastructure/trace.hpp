#ifndef TRACE_HPP
#define TRACE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The trace: the records of the model's calls on the examples, each a call on many examples at once (one for them
// all, as the model tracer makes it), which owns everything evaluated under it, the step budget each example has, and
// the steps each example of a record takes in all, kept up to date by every write so that no write counts them
// afresh. A step is charged against every example of a call at once, even one made on some of its rows only, so the
// steps kept for a record bound what each of its examples takes, and are exactly that when every call runs on every
// row.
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
