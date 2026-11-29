#ifndef PW_HOLE_SUBSTITUTER_HPP
#define PW_HOLE_SUBSTITUTER_HPP

#include <cstdint>
#include <map>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"

// Applies a binding of extension terms (holes, `?k`) to an expression: each bound hole becomes its value, and only
// what holds a bound hole is rebuilt, so an expression without one is returned as it is. A bound value is not
// substituted into again.
template<typename IMakeFunctor>
struct pw_hole_substituter {
    pw_hole_substituter(IMakeFunctor& make_functor);
    const expr* substitute_holes(const expr* e, const std::map<uint32_t, const expr*>& bindings);
private:
    IMakeFunctor& make_functor_;
};

#define PW_HOLE_SUBSTITUTER_TEMPLATE template<typename IMakeFunctor>
#define PW_HOLE_SUBSTITUTER          pw_hole_substituter<IMakeFunctor>

PW_HOLE_SUBSTITUTER_TEMPLATE PW_HOLE_SUBSTITUTER::pw_hole_substituter(IMakeFunctor& make_functor)
    : make_functor_(make_functor) {}

PW_HOLE_SUBSTITUTER_TEMPLATE const expr* PW_HOLE_SUBSTITUTER::substitute_holes(
    const expr* e, const std::map<uint32_t, const expr*>& bindings) {
    if (bindings.empty())
        return e;
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr) {
        const auto bound = bindings.find(hole->index);
        return bound == bindings.end() ? e : bound->second;
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    std::vector<const expr*> args;
    args.reserve(functor.args.size());
    bool changed = false;
    for (const expr* arg : functor.args) {
        args.push_back(substitute_holes(arg, bindings));
        changed = changed || args.back() != arg;
    }
    return changed ? make_functor_.make_functor(functor.id, args) : e;
}

#undef PW_HOLE_SUBSTITUTER
#undef PW_HOLE_SUBSTITUTER_TEMPLATE

#endif
