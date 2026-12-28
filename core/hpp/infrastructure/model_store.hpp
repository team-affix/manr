#ifndef MODEL_STORE_HPP
#define MODEL_STORE_HPP

#include <memory>
#include "value_objects/function_definition.hpp"

// One model kept aside, or none.
struct model_store {
    model_store();
    const std::shared_ptr<const function_definition>& get_model() const;
    void set_model(std::shared_ptr<const function_definition> model);
private:
    std::shared_ptr<const function_definition> model_;
};

#endif
