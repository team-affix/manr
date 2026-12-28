#ifndef ROOT_MODEL_STORE_HPP
#define ROOT_MODEL_STORE_HPP

#include "value_objects/expression.hpp"

// The expression every episode of a search starts from: the model as it was when the search began.
struct root_model_store {
    root_model_store();
    const expression& get_root() const;
    void set_root(expression root);
private:
    expression root_;
};

#endif
