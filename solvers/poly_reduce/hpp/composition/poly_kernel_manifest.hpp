#ifndef POLY_KERNEL_MANIFEST_HPP
#define POLY_KERNEL_MANIFEST_HPP

#include <cstddef>
#include "infrastructure/abs_input_interner.hpp"
#include "infrastructure/arith_literal_maker.hpp"
#include "infrastructure/arith_literal_table.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/hole_finder.hpp"
#include "infrastructure/numbered_symbol_interner.hpp"
#include "infrastructure/poly_adder.hpp"
#include "infrastructure/poly_degree_splitter.hpp"
#include "infrastructure/poly_division_screener.hpp"
#include "infrastructure/poly_exponentiator.hpp"
#include "infrastructure/poly_gcd_finder.hpp"
#include "infrastructure/poly_horner_renderer.hpp"
#include "infrastructure/poly_infix_printer.hpp"
#include "infrastructure/poly_integer_root_finder.hpp"
#include "infrastructure/poly_linear_factor_finder.hpp"
#include "infrastructure/poly_monomial_multiplier.hpp"
#include "infrastructure/poly_multiplier.hpp"
#include "infrastructure/poly_parser.hpp"
#include "infrastructure/poly_polynomial_finder.hpp"
#include "infrastructure/poly_quotient_finder.hpp"
#include "infrastructure/poly_render_cost_measurer.hpp"
#include "infrastructure/poly_renderer.hpp"
#include "infrastructure/poly_root_finder.hpp"
#include "infrastructure/poly_subtractor.hpp"
#include "infrastructure/symbol_table.hpp"
#include "value_objects/poly_limits.hpp"
#include "value_objects/poly_symbols.hpp"

// Everything about polynomials that is not a rule or a search: the pool, symbols (and the interners of numbered and
// input symbols), literals, holes, exact arithmetic, the normal form oracle, renderers and their cost, root and
// linear-factor finding, and infix text in and out. Every polynomial solver owns one.
struct poly_kernel_manifest {
    struct numbered_interner_t : numbered_symbol_interner<symbol_table> {
        using numbered_symbol_interner<symbol_table>::numbered_symbol_interner;
    };
    struct input_interner_t : abs_input_interner<symbol_table> {
        using abs_input_interner<symbol_table>::abs_input_interner;
    };
    struct literal_maker_t : arith_literal_maker<symbol_table, expr_pool, arith_literal_table> {
        using arith_literal_maker<symbol_table, expr_pool, arith_literal_table>::arith_literal_maker;
    };
    struct multiplier_t : poly_multiplier<poly_monomial_multiplier> {
        using poly_multiplier<poly_monomial_multiplier>::poly_multiplier;
    };
    struct exponentiator_t : poly_exponentiator<multiplier_t> {
        using poly_exponentiator<multiplier_t>::poly_exponentiator;
    };
    struct quotient_finder_t : poly_quotient_finder<multiplier_t, poly_subtractor> {
        using poly_quotient_finder<multiplier_t, poly_subtractor>::poly_quotient_finder;
    };
    using gcd_finder_base_t =
        poly_gcd_finder<quotient_finder_t, multiplier_t, poly_subtractor, poly_monomial_multiplier, poly_degree_splitter>;
    struct gcd_finder_t : gcd_finder_base_t {
        using gcd_finder_base_t::gcd_finder_base_t;
    };
    struct polynomial_finder_t
        : poly_polynomial_finder<arith_literal_table, poly_adder, poly_subtractor, multiplier_t, exponentiator_t> {
        using poly_polynomial_finder<arith_literal_table, poly_adder, poly_subtractor, multiplier_t,
                                     exponentiator_t>::poly_polynomial_finder;
    };
    struct renderer_t : poly_renderer<expr_pool, literal_maker_t> {
        using poly_renderer<expr_pool, literal_maker_t>::poly_renderer;
    };
    struct horner_t : poly_horner_renderer<expr_pool, literal_maker_t, renderer_t> {
        using poly_horner_renderer<expr_pool, literal_maker_t, renderer_t>::poly_horner_renderer;
    };
    using roots_base_t = poly_root_finder<poly_adder, poly_subtractor, multiplier_t, exponentiator_t,
                                          quotient_finder_t, poly_integer_root_finder>;
    struct roots_t : roots_base_t {
        using roots_base_t::roots_base_t;
    };
    struct linear_factors_t : poly_linear_factor_finder<quotient_finder_t> {
        using poly_linear_factor_finder<quotient_finder_t>::poly_linear_factor_finder;
    };
    struct parser_t : poly_parser<symbol_table, expr_pool, expr_pool, literal_maker_t, arith_literal_table> {
        using poly_parser<symbol_table, expr_pool, expr_pool, literal_maker_t, arith_literal_table>::poly_parser;
    };
    struct printer_t : poly_infix_printer<symbol_table> {
        using poly_infix_printer<symbol_table>::poly_infix_printer;
    };

    poly_kernel_manifest(const poly_limits& limits);

    poly_limits limits_;
    symbol_table symbols_;
    numbered_interner_t numbered_interner_;
    input_interner_t input_interner_;
    expr_pool exprs_;
    expr_cost_measurer cost_measurer_;
    poly_symbols poly_symbols_;
    arith_literal_table literal_table_;
    literal_maker_t literal_maker_;
    hole_finder hole_finder_;
    poly_monomial_multiplier monomial_multiplier_;
    poly_degree_splitter degree_splitter_;
    poly_adder adder_;
    poly_subtractor subtractor_;
    multiplier_t multiplier_;
    exponentiator_t exponentiator_;
    quotient_finder_t quotient_finder_;
    gcd_finder_t gcd_finder_;
    poly_integer_root_finder integer_root_finder_;
    linear_factors_t linear_factors_;
    poly_division_screener division_screener_;
    polynomial_finder_t polynomial_finder_;
    renderer_t renderer_;
    poly_render_cost_measurer render_cost_measurer_;
    horner_t horner_;
    roots_t roots_;
    parser_t parser_;
    printer_t printer_;
};

#endif
