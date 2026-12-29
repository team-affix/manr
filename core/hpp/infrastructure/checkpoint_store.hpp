#ifndef CHECKPOINT_STORE_HPP
#define CHECKPOINT_STORE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/checkpoint.hpp"

// Holds the checkpoints a search may go back to, in the order they were added.
struct checkpoint_store {
    checkpoint_store();
    size_t get_checkpoint_count() const;
    const checkpoint& get_checkpoint(size_t index) const;
    void add_checkpoint(checkpoint added);
    void set_checkpoint(size_t index, checkpoint replacement);
private:
    std::vector<checkpoint> checkpoints_;
};

#endif
