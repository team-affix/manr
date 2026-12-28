#include "infrastructure/model_store.hpp"
#include <utility>


model_store::model_store()
    : model_(nullptr) {}

const std::shared_ptr<const function_definition>& model_store::get_model() const {
    return model_;
}

void model_store::set_model(std::shared_ptr<const function_definition> model) {
    model_ = std::move(model);
}
