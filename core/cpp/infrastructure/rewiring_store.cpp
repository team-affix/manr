#include "infrastructure/rewiring_store.hpp"

rewiring_store::rewiring_store()
    : rewired_(0)
    , written_(0) {}

size_t rewiring_store::get_rewired() const {
    return rewired_;
}

void rewiring_store::increment_rewired() {
    ++rewired_;
}

size_t rewiring_store::get_written() const {
    return written_;
}

void rewiring_store::increment_written() {
    ++written_;
}
