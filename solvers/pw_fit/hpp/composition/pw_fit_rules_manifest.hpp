#ifndef PW_FIT_RULES_MANIFEST_HPP
#define PW_FIT_RULES_MANIFEST_HPP

#include <cstdint>
#include "hypotheses/abs_closing_hypotheses.hpp"
#include "infrastructure/arith_hole_solver.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/hole_collector.hpp"
#include "infrastructure/hole_finder.hpp"
#include "infrastructure/pw_assembler.hpp"
#include "infrastructure/pw_builder.hpp"
#include "infrastructure/pw_hole_matcher.hpp"
#include "infrastructure/pw_hole_substituter.hpp"
#include "infrastructure/pw_uncovered_branch_finder.hpp"
#include "rules/pw_branch_absorber.hpp"
#include "rules/pw_extension_binder.hpp"
#include "value_objects/pw_symbols.hpp"

// The piecewise rules every fitting solver shares, over one domain's hypotheses and evaluator. `binder_` binds a data
// piecewise's catch-all to a model the hypotheses propose, closed over the piecewise's own inputs (`closing_`), and
// drops the branches it reproduces; `absorber_` drops the branches a model already in place reproduces. A branch is
// reproduced when the model's value at its input matches its label under one binding of the label's holes, solved over
// the domain's `add`, `sub`, `mul` and `pow`, and both rules carry that binding into the branches they keep. `builder_`
// turns data points into the piecewise a search starts from, and `matcher_` and `substituter_` are how a test or a
// benchmark checks that a result reproduces a sample.
template<typename IProposeHypotheses, typename IEvaluateAt, typename IMakeFunction, typename IFindLiteralValue,
         typename IMakeLiteral>
struct pw_fit_rules_manifest {
    struct closing_t : abs_closing_hypotheses<IProposeHypotheses, IMakeFunction> {
        using abs_closing_hypotheses<IProposeHypotheses, IMakeFunction>::abs_closing_hypotheses;
    };
    struct assembler_t : pw_assembler<expr_pool> {
        using pw_assembler<expr_pool>::pw_assembler;
    };
    struct builder_t : pw_builder<expr_pool, expr_pool, assembler_t> {
        using pw_builder<expr_pool, expr_pool, assembler_t>::pw_builder;
    };
    struct solver_t : arith_hole_solver<IFindLiteralValue, IMakeLiteral, expr_pool, hole_collector> {
        using arith_hole_solver<IFindLiteralValue, IMakeLiteral, expr_pool, hole_collector>::arith_hole_solver;
    };
    struct substituter_t : pw_hole_substituter<expr_pool> {
        using pw_hole_substituter<expr_pool>::pw_hole_substituter;
    };
    struct matcher_t : pw_hole_matcher<solver_t, substituter_t, hole_finder> {
        using pw_hole_matcher<solver_t, substituter_t, hole_finder>::pw_hole_matcher;
    };
    using uncovered_finder_base_t =
        pw_uncovered_branch_finder<IEvaluateAt, matcher_t, substituter_t, hole_finder, hole_collector>;
    struct uncovered_finder_t : uncovered_finder_base_t {
        using uncovered_finder_base_t::uncovered_finder_base_t;
    };
    struct binder_t : pw_extension_binder<closing_t, uncovered_finder_t, assembler_t, substituter_t> {
        using pw_extension_binder<closing_t, uncovered_finder_t, assembler_t, substituter_t>::pw_extension_binder;
    };
    struct absorber_t : pw_branch_absorber<uncovered_finder_t, assembler_t, substituter_t> {
        using pw_branch_absorber<uncovered_finder_t, assembler_t, substituter_t>::pw_branch_absorber;
    };

    pw_fit_rules_manifest(IProposeHypotheses& propose_hypotheses,
                          IEvaluateAt& evaluate_at,
                          IMakeFunction& make_function,
                          IFindLiteralValue& find_literal_value,
                          IMakeLiteral& make_literal,
                          expr_pool& exprs,
                          pw_symbols symbols,
                          uint32_t point_symbol,
                          uint32_t add_symbol,
                          uint32_t sub_symbol,
                          uint32_t mul_symbol,
                          uint32_t pow_symbol);

    closing_t closing_;
    assembler_t assembler_;
    builder_t builder_;
    hole_collector hole_collector_;
    hole_finder hole_finder_;
    solver_t solver_;
    substituter_t substituter_;
    matcher_t matcher_;
    uncovered_finder_t uncovered_finder_;
    binder_t binder_;
    absorber_t absorber_;
};

#define PW_FIT_RULES_MANIFEST_TEMPLATE                                                                              \
    template<typename IProposeHypotheses, typename IEvaluateAt, typename IMakeFunction, typename IFindLiteralValue, \
             typename IMakeLiteral>
#define PW_FIT_RULES_MANIFEST \
    pw_fit_rules_manifest<IProposeHypotheses, IEvaluateAt, IMakeFunction, IFindLiteralValue, IMakeLiteral>

PW_FIT_RULES_MANIFEST_TEMPLATE PW_FIT_RULES_MANIFEST::pw_fit_rules_manifest(IProposeHypotheses& propose_hypotheses,
                                                                            IEvaluateAt& evaluate_at,
                                                                            IMakeFunction& make_function,
                                                                            IFindLiteralValue& find_literal_value,
                                                                            IMakeLiteral& make_literal,
                                                                            expr_pool& exprs,
                                                                            pw_symbols symbols,
                                                                            uint32_t point_symbol,
                                                                            uint32_t add_symbol,
                                                                            uint32_t sub_symbol,
                                                                            uint32_t mul_symbol,
                                                                            uint32_t pow_symbol)
    : closing_(propose_hypotheses, make_function, point_symbol)
    , assembler_(exprs, symbols)
    , builder_(exprs, exprs, assembler_, symbols)
    , hole_collector_()
    , hole_finder_()
    , solver_(find_literal_value, make_literal, exprs, hole_collector_, add_symbol, sub_symbol, mul_symbol, pow_symbol)
    , substituter_(exprs)
    , matcher_(solver_, substituter_, hole_finder_)
    , uncovered_finder_(evaluate_at, matcher_, substituter_, hole_finder_, hole_collector_, symbols,
                        {make_literal.make_literal(0), make_literal.make_literal(1)})
    , binder_(closing_, uncovered_finder_, assembler_, substituter_, symbols)
    , absorber_(uncovered_finder_, assembler_, substituter_, symbols) {}

#undef PW_FIT_RULES_MANIFEST
#undef PW_FIT_RULES_MANIFEST_TEMPLATE

#endif
