#include "infrastructure/function_pool.hpp"
#include "debug_assert.hpp"

function_pool::function_pool()
    : roots_() {}

context_id function_pool::insert(const node* root) {
    roots_.push_back(root);
    return roots_.size() - 1;
}

void function_pool::set(context_id body, const node* root) {
    DEBUG_ASSERT(body < roots_.size());
    roots_[body] = root;
}

const node* function_pool::get(context_id body) const {
    DEBUG_ASSERT(body < roots_.size());
    return roots_[body];
}
