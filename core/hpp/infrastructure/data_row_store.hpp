#ifndef DATA_ROW_STORE_HPP
#define DATA_ROW_STORE_HPP

#include <cstddef>
#include <memory>
#include <unordered_map>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"

// The data rows: the model's invocation on each example, which it owns, with the steps that row takes, as the record
// of the model's own call would hold them; and the budget every row has. Destroyed before the registry that made the
// invocations.
struct data_row_store {
    data_row_store();
    size_t get_step_budget() const;
    void set_step_budget(size_t step_budget);
    void insert_data_row(std::unique_ptr<invocation, invocation_releaser> root, size_t steps);
    size_t get_steps(const invocation* root) const;
    void set_steps(const invocation* root, size_t steps);
private:
    struct data_row {
        std::unique_ptr<invocation, invocation_releaser> root;
        size_t steps;
    };
    using map_t = std::unordered_map<const invocation*, data_row>;

    size_t step_budget_;
    map_t rows_;
};

#endif
