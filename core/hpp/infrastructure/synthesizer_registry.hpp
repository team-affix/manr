#ifndef SYNTHESIZER_REGISTRY_HPP
#define SYNTHESIZER_REGISTRY_HPP

#include <vector>
#include "value_objects/registered_synthesizer.hpp"

// The synthesizers a solving session tries, in the order they were registered. Every place that wants candidates for
// a data set (the start, every cut) asks these same ones.
struct synthesizer_registry {
    synthesizer_registry(std::vector<registered_synthesizer> synthesizers);
    void add_synthesizer(registered_synthesizer added);
    const std::vector<registered_synthesizer>& get_synthesizers() const;
private:
    std::vector<registered_synthesizer> synthesizers_;
};

#endif
