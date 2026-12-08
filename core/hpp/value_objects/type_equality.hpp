#ifndef TYPE_EQUALITY_HPP
#define TYPE_EQUALITY_HPP

#include <any>
#include <functional>

// How two values of one base type are compared. Made by the domain that defines the type and found only in the
// equality table. Holds a callable, so it has no `operator<=>`.
struct type_equality {
    std::function<bool(const std::any&, const std::any&)> equals;
};

#endif
