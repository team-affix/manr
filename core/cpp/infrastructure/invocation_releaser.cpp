#include "infrastructure/invocation_releaser.hpp"

#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_registry.hpp"

void invocation_releaser::operator()(invocation* released) const {
    registry_->erase_invocation(released);
    delete released;
}
