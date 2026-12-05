#ifndef FUNCTION_POOL_HPP
#define FUNCTION_POOL_HPP

#include <vector>
#include "value_objects/context_id.hpp"
#include "value_objects/node.hpp"

// Maps each body ID to the root of that body's syntax. Flat: no body is defined inside another. Each search state has
// its own pool, so rewriting a body changes only that state's entry; IDs, and the definitions that hold them, stay
// valid in every copy.
struct function_pool {
    function_pool();
    context_id insert(const node* root);
    void set(context_id body, const node* root);
    const node* get(context_id body) const;
private:
    using vec_t = std::vector<const node*>;

    vec_t roots_;
};

#endif
