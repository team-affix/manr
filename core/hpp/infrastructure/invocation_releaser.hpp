#ifndef INVOCATION_RELEASER_HPP
#define INVOCATION_RELEASER_HPP

struct invocation;
struct invocation_registry;

// The deleter of every invocation the registry makes: removes it from the registry, then frees it. Freeing it frees
// the invocations its records own the same way, so a whole subtree leaves the registry at once.
struct invocation_releaser {
    invocation_registry* registry_;
    void operator()(invocation* released) const;
};

#endif
