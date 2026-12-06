#ifndef RECORD_HPP
#define RECORD_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include "infrastructure/invocation_releaser.hpp"

struct invocation;

// What one node did in one invocation: the value it gave, the steps charged while it ran (the invocations it owns
// included, its children not), and the invocations made there, which it owns. A param or a reference charges nothing
// and makes none. It owns invocations, so it moves and is never copied or compared.
struct record {
    std::any output;
    size_t steps;
    std::vector<std::unique_ptr<invocation, invocation_releaser>> subcalls;
};

#endif
