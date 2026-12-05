#include "infrastructure/invocation_porter.hpp"

void invocation_porter::port_invocation(std::unique_ptr<invocation, invocation_releaser>& owned,
                                        invocation_registry& target) const {
    owned.get_deleter().registry_->erase_invocation(owned.get());
    target.register_invocation(owned.get());
    owned.get_deleter().registry_ = &target;
    for (auto& [at, subcall] : owned->subcalls)
        port_invocation(subcall, target);
}
