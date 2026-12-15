#ifndef EXAMPLE_DEDUPLICATOR_HPP
#define EXAMPLE_DEDUPLICATOR_HPP

#include <vector>
#include "value_objects/example.hpp"

// Drops every example whose inputs repeat an earlier one's, keeping the first. A cut's rows repeat often (a context
// run many times on the same inputs), and a synthesizer needs each input once.
struct example_deduplicator {
    std::vector<example> deduplicate(const std::vector<example>& examples) const;
};

#endif
