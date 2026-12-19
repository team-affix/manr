#ifndef REWIRING_STORE_HPP
#define REWIRING_STORE_HPP

#include <cstddef>

// How often a cut was rewired (wires other than its own chosen for it), and how often a rewired cut was then written.
struct rewiring_store {
    rewiring_store();
    size_t get_rewired() const;
    void increment_rewired();
    size_t get_written() const;
    void increment_written();
private:
    size_t rewired_;
    size_t written_;
};

#endif
