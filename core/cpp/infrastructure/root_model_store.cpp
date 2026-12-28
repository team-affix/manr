#include "infrastructure/root_model_store.hpp"
#include <utility>


root_model_store::root_model_store()
    : root_(expression{.parameter_count = 0, .roots = {}, .nodes = {}}) {}

const expression& root_model_store::get_root() const {
    return root_;
}

void root_model_store::set_root(expression root) {
    root_ = std::move(root);
}
