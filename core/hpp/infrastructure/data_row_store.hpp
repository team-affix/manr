#ifndef DATA_ROW_STORE_HPP
#define DATA_ROW_STORE_HPP

#include <cstddef>
#include <memory>
#include <unordered_map>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"

// The data rows: the model's invocation on each example, which it owns, and that row's slack, the steps of its budget
// it has not spent. Destroyed before the registry that made the invocations.
struct data_row_store {
    data_row_store();
    void insert_data_row(std::unique_ptr<invocation, invocation_releaser> root, size_t slack);
    size_t get_slack(const invocation* root) const;
    void set_slack(const invocation* root, size_t slack);
private:
    struct data_row {
        std::unique_ptr<invocation, invocation_releaser> root;
        size_t slack;
    };
    using map_t = std::unordered_map<const invocation*, data_row>;

    map_t rows_;
};

#endif
