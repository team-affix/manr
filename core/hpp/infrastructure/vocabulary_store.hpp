#ifndef VOCABULARY_STORE_HPP
#define VOCABULARY_STORE_HPP

#include <memory>
#include <vector>
#include "value_objects/function_definition.hpp"

// The definitions a new term may call: the primitives, and the helpers the model has now. The search sets them as
// helpers come and go; what builds terms reads them.
struct vocabulary_store {
    vocabulary_store();
    void set_definitions(std::vector<std::shared_ptr<const function_definition>> definitions);
    const std::vector<std::shared_ptr<const function_definition>>& get_definitions() const;
private:
    std::vector<std::shared_ptr<const function_definition>> definitions_;
};

#endif
