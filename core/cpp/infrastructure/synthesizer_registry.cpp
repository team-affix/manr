#include "infrastructure/synthesizer_registry.hpp"
#include <utility>


synthesizer_registry::synthesizer_registry(std::vector<registered_synthesizer> synthesizers)
    : synthesizers_(std::move(synthesizers)) {}

void synthesizer_registry::add_synthesizer(registered_synthesizer added) {
    synthesizers_.push_back(added);
}

const std::vector<registered_synthesizer>& synthesizer_registry::get_synthesizers() const {
    return synthesizers_;
}
