#ifndef INVOCATION_PORTER_HPP
#define INVOCATION_PORTER_HPP

#include <memory>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/invocation.hpp"

// Ports an invocation and everything it called to another registry: each leaves the registry its deleter names,
// joins the target, and its deleter is pointed at the target. Nothing is copied or evaluated again. This is how an
// accepted candidate's invocations, made against a scratch registry, become real.
struct invocation_porter {
    void port_invocation(std::unique_ptr<invocation, invocation_releaser>& owned, invocation_registry& target) const;
};

#endif
