#include "infrastructure/invocation_releaser.hpp"

#include "infrastructure/invocation_registry.hpp"
#include "value_objects/invocation.hpp"

void invocation_releaser::operator()(const invocation* released) const {
    registry_->erase_invocation(released);
    delete released;
}
