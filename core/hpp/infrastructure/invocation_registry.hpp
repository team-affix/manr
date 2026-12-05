#ifndef INVOCATION_REGISTRY_HPP
#define INVOCATION_REGISTRY_HPP

#include <any>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/context_id.hpp"
#include "value_objects/invocation.hpp"

// Makes invocations and knows, for each context, every invocation of it alive anywhere in the tree. An invocation
// leaves its context's invocations when it is destroyed, through its deleter. Importing takes over an invocation and
// everything it called from another registry, as when an accepted candidate's invocations, made against a scratch
// registry, become real; nothing is copied or evaluated again. The registry must outlive its invocations.
struct invocation_registry {
    invocation_registry();
    std::unique_ptr<invocation, invocation_releaser> make_invocation(context_id context,
                                                                     std::vector<std::any> arguments);
    const std::unordered_set<const invocation*>& get_context_invocations(context_id context) const;
    void import_invocation(std::unique_ptr<invocation, invocation_releaser>& owned);
    void erase_invocation(const invocation* released);
private:
    using set_t = std::unordered_set<const invocation*>;
    using map_t = std::unordered_map<context_id, set_t>;

    map_t invocations_;
    set_t no_invocations_;
};

#endif
