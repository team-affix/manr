#ifndef PW_EXTENSION_BINDER_HPP
#define PW_EXTENSION_BINDER_HPP

#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/pw_coverage.hpp"
#include "value_objects/pw_data_point.hpp"
#include "value_objects/pw_symbols.hpp"
#include "value_objects/rewrite.hpp"

// Local rule, and the macro step of the piecewise algebra: when a piecewise's otherwise is an extension term, it
// asks the injected hypothesis sources what that term could be resolved to, given the branches as data. For each
// hypothesis that reproduces at least one branch (checked in detection), it detects one rewrite: resolve the term to
// that hypothesis and drop every branch it reproduces, in one step. The rewrite only assembles the result.
//
// The extension term is resolved where it stands, so this assumes it occurs nowhere else (the builder makes
// exactly one occurrence). Only a piecewise whose branches are all data points (`case`) is bound. The branches it
// drops are reproduced under one binding of the holes their labels hold, and the result carries that binding: the
// kept branches holding the same holes get their bound values (a hole is one value everywhere).
template<typename IProposeHypotheses, typename IFindUncovered, typename IAssemble, typename ISubstituteHoles>
struct pw_extension_binder {
    pw_extension_binder(IProposeHypotheses& propose_hypotheses,
                        IFindUncovered& find_uncovered,
                        IAssemble& assemble,
                        ISubstituteHoles& substitute_holes,
                        pw_symbols symbols);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    IProposeHypotheses& propose_hypotheses_;
    IFindUncovered& find_uncovered_;
    IAssemble& assemble_;
    ISubstituteHoles& substitute_holes_;
    pw_symbols symbols_;
};

#define PW_EXTENSION_BINDER_TEMPLATE \
    template<typename IProposeHypotheses, typename IFindUncovered, typename IAssemble, typename ISubstituteHoles>
#define PW_EXTENSION_BINDER pw_extension_binder<IProposeHypotheses, IFindUncovered, IAssemble, ISubstituteHoles>

PW_EXTENSION_BINDER_TEMPLATE PW_EXTENSION_BINDER::pw_extension_binder(
    IProposeHypotheses& propose_hypotheses,
    IFindUncovered& find_uncovered,
    IAssemble& assemble,
    ISubstituteHoles& substitute_holes,
    pw_symbols symbols)
    : propose_hypotheses_(propose_hypotheses)
    , find_uncovered_(find_uncovered)
    , assemble_(assemble)
    , substitute_holes_(substitute_holes)
    , symbols_(symbols) {}

PW_EXTENSION_BINDER_TEMPLATE void PW_EXTENSION_BINDER::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    const bool piecewise = functor != nullptr && functor->id == symbols_.piecewise;
    if (!piecewise)
        return;
    const bool open = std::holds_alternative<expr::var>(functor->args.back()->content);
    if (!open)
        return;
    const std::vector<const expr*> branches(functor->args.begin(), functor->args.end() - 1);
    std::vector<pw_data_point> points;
    points.reserve(branches.size());
    for (const expr* branch : branches) {
        const expr::functor& branch_functor = std::get<expr::functor>(branch->content);
        if (branch_functor.id != symbols_.branch)
            return;
        points.push_back(pw_data_point{.input = branch_functor.args[0], .output = branch_functor.args[1]});
    }
    std::vector<const expr*> hypotheses;
    propose_hypotheses_.propose_hypotheses(points, hypotheses);
    for (const expr* hypothesis : hypotheses) {
        const pw_coverage coverage = find_uncovered_.find_uncovered(branches, hypothesis);
        const bool reproduces_none = coverage.uncovered.size() == branches.size();
        if (reproduces_none)
            continue;
        out.push_back([this, coverage, hypothesis]() {
            return substitute_holes_.substitute_holes(assemble_.assemble(coverage.uncovered, hypothesis),
                                                      coverage.bindings);
        });
    }
}

#undef PW_EXTENSION_BINDER
#undef PW_EXTENSION_BINDER_TEMPLATE

#endif
