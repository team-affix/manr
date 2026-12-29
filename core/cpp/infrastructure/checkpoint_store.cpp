#include "infrastructure/checkpoint_store.hpp"
#include <utility>

checkpoint_store::checkpoint_store()
    : checkpoints_() {}

size_t checkpoint_store::get_checkpoint_count() const {
    return checkpoints_.size();
}

const checkpoint& checkpoint_store::get_checkpoint(size_t index) const {
    return checkpoints_.at(index);
}

void checkpoint_store::add_checkpoint(checkpoint added) {
    checkpoints_.push_back(std::move(added));
}

void checkpoint_store::set_checkpoint(size_t index, checkpoint replacement) {
    checkpoints_.at(index) = std::move(replacement);
}
