#ifndef ABS_BODY_FINDER_HPP
#define ABS_BODY_FINDER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include "value_objects/expr.hpp"

// Finds a function's body under exactly `count` binders, however they are written (`lam(lam(b))` or `lams(2, b)`).
template<typename ICountBinders>
struct abs_body_finder {
    abs_body_finder(ICountBinders& count_binders);
    // Nothing when the function is not exactly that many binders deep before its body begins.
    std::optional<const expr*> find_body(const expr* function, size_t count) const;
private:
    ICountBinders& count_binders_;
};

#define ABS_BODY_FINDER_TEMPLATE template<typename ICountBinders>
#define ABS_BODY_FINDER          abs_body_finder<ICountBinders>

ABS_BODY_FINDER_TEMPLATE ABS_BODY_FINDER::abs_body_finder(ICountBinders& count_binders)
    : count_binders_(count_binders) {}

ABS_BODY_FINDER_TEMPLATE std::optional<const expr*> ABS_BODY_FINDER::find_body(const expr* function,
                                                                               size_t count) const {
    const expr* body = function;
    size_t remaining = count;
    while (remaining > 0) {
        const size_t binders = count_binders_.count_binders(body);
        if (binders == 0 || binders > remaining)
            return std::nullopt;
        remaining -= binders;
        body = std::get<expr::functor>(body->content).args.back();
    }
    return body;
}

#undef ABS_BODY_FINDER
#undef ABS_BODY_FINDER_TEMPLATE

#endif
