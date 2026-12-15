#include "infrastructure/vocabulary_store.hpp"
#include <utility>


vocabulary_store::vocabulary_store()
    : definitions_() {}

void vocabulary_store::set_definitions(std::vector<std::shared_ptr<const function_definition>> definitions) {
    definitions_ = std::move(definitions);
}

const std::vector<std::shared_ptr<const function_definition>>& vocabulary_store::get_definitions() const {
    return definitions_;
}
