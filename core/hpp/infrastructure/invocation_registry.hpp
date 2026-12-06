#ifndef INVOCATION_REGISTRY_HPP
#define INVOCATION_REGISTRY_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <unordered_map>
#include <vector>
#include "infrastructure/body.hpp"
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"

// Makes invocations and knows, for each body, every invocation of it alive. An invocation is scratch from when it is
// made until it is accepted: prospective work makes scratch invocations, which are either dropped or, once the work
// is kept, accepted together with everything they called. A body's invocations of one kind are listed in the order
// made, except that a destroyed one's place is taken by the last. An invocation leaves when it is destroyed, through
// its deleter. The registry must outlive its invocations.
struct invocation_registry {
    invocation_registry();
    std::unique_ptr<invocation, invocation_releaser> make_invocation(std::shared_ptr<const body> callee,
                                                                     std::vector<std::any> arguments);
    const std::vector<invocation*>& get_body_invocations(const body* callee) const;
    const std::vector<invocation*>& get_scratch_invocations(const body* callee) const;
    void accept_invocation(invocation* accepted);
    void erase_invocation(invocation* released);
private:
    struct place {
        bool scratch;
        size_t index;
    };
    using vec_t = std::vector<invocation*>;
    using map_t = std::unordered_map<const body*, vec_t>;
    using place_map_t = std::unordered_map<const invocation*, place>;

    void remove(map_t& from, invocation* removed, size_t index);

    map_t accepted_;
    map_t scratch_;
    place_map_t places_;
    vec_t no_invocations_;
};

#endif
