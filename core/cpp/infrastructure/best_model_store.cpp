#include "infrastructure/best_model_store.hpp"
#include <limits>
#include <utility>


best_model_store::best_model_store()
    : size_(std::numeric_limits<size_t>::max())
    , iteration_(0)
    , printed_() {}

size_t best_model_store::get_size() const {
    return size_;
}

size_t best_model_store::get_iteration() const {
    return iteration_;
}

const std::string& best_model_store::get_printed() const {
    return printed_;
}

void best_model_store::set_best(size_t size, size_t iteration, std::string printed) {
    size_ = size;
    iteration_ = iteration;
    printed_ = std::move(printed);
}
