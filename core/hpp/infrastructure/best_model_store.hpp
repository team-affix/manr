#ifndef BEST_MODEL_STORE_HPP
#define BEST_MODEL_STORE_HPP

#include <cstddef>
#include <string>

// The smallest model the search has held so far: its size, the iteration it was found at, and how it printed.
struct best_model_store {
    best_model_store();
    size_t get_size() const;
    size_t get_iteration() const;
    const std::string& get_printed() const;
    void set_best(size_t size, size_t iteration, std::string printed);
private:
    size_t size_;
    size_t iteration_;
    std::string printed_;
};

#endif
