#ifndef SUBTERM_DETECTOR_HPP
#define SUBTERM_DETECTOR_HPP

#include <cstddef>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/rewrite.hpp"

// Lifts a local rule set (rules that only look at the expression they are handed) to every position of an expression.
// Each rewrite detected at a subterm is wrapped so that, when invoked, it performs the local rewrite and rebuilds the
// path from that subterm back up to the expression it was handed, through the pool. Nothing is rebuilt until a rewrite
// is taken.
template<typename IDetectLocal, typename IMakeFunctor>
struct subterm_detector {
    subterm_detector(IDetectLocal& detect_local, IMakeFunctor& make_functor);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    IDetectLocal& detect_local_;
    IMakeFunctor& make_functor_;
};

#define SUBTERM_DETECTOR_TEMPLATE template<typename IDetectLocal, typename IMakeFunctor>
#define SUBTERM_DETECTOR          subterm_detector<IDetectLocal, IMakeFunctor>

SUBTERM_DETECTOR_TEMPLATE SUBTERM_DETECTOR::subterm_detector(IDetectLocal& detect_local, IMakeFunctor& make_functor)
    : detect_local_(detect_local)
    , make_functor_(make_functor) {}

SUBTERM_DETECTOR_TEMPLATE void SUBTERM_DETECTOR::detect(const expr* e, std::vector<rewrite>& out) {
    detect_local_.detect(e, out);
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr)
        return;
    for (size_t position = 0; position < functor->args.size(); ++position) {
        std::vector<rewrite> arg_rewrites;
        detect(functor->args[position], arg_rewrites);
        for (rewrite& arg_rewrite : arg_rewrites) {
            out.push_back([this, functor, position, inner = std::move(arg_rewrite)]() -> const expr* {
                std::vector<const expr*> args = functor->args;
                args[position] = inner();
                return make_functor_.make_functor(functor->id, args);
            });
        }
    }
}

#undef SUBTERM_DETECTOR
#undef SUBTERM_DETECTOR_TEMPLATE

#endif
