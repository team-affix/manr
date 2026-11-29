#ifndef POLY_FIT_HYPOTHESES_MANIFEST_HPP
#define POLY_FIT_HYPOTHESES_MANIFEST_HPP

#include <cstdint>
#include <string>
#include <vector>
#include "composition/poly_kernel_manifest.hpp"
#include "hypotheses/poly_interpolation_hypotheses.hpp"
#include "hypotheses/poly_residue_hypotheses.hpp"
#include "hypotheses/poly_split_hypotheses.hpp"
#include "hypotheses/pw_constant_hypotheses.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/hole_finder.hpp"
#include "infrastructure/poly_condition_evaluator.hpp"
#include "infrastructure/poly_interpolator.hpp"
#include "infrastructure/poly_monomial_evaluator.hpp"
#include "infrastructure/poly_point_evaluator.hpp"
#include "infrastructure/poly_polynomial_evaluator.hpp"
#include "infrastructure/poly_sample_converter.hpp"
#include "infrastructure/poly_sample_finder.hpp"
#include "infrastructure/pw_evaluator.hpp"
#include "infrastructure/pw_combined_proposer.hpp"
#include "value_objects/poly_fit_limits.hpp"
#include "value_objects/pw_symbols.hpp"

// Polynomial fitting over the given index variables (`#k`), as a hypothesis source and an evaluator: given data points
// whose inputs are `point(v1, ..., vk)` of literals, `hypotheses_` proposes constants, interpolated polynomials,
// piecewise polynomials over intervals of one variable and, over one variable, periodic ones (a polynomial per residue
// class, regions `eq(mod(x, m), r)`); `pw_evaluator_` evaluates any of them at a point. Another domain that reduces
// part of its problem to polynomial data owns one per set of variables.
struct poly_fit_hypotheses_manifest {
    using kernel_t = poly_kernel_manifest;

    // ---- support: what the hypotheses use ----
    struct converter_t : poly_sample_converter<kernel_t::literal_maker_t, expr_pool> {
        using poly_sample_converter<kernel_t::literal_maker_t, expr_pool>::poly_sample_converter;
    };
    struct sample_finder_t : poly_sample_finder<arith_literal_table> {
        using poly_sample_finder<arith_literal_table>::poly_sample_finder;
    };
    struct polynomial_evaluator_t : poly_polynomial_evaluator<poly_monomial_evaluator> {
        using poly_polynomial_evaluator<poly_monomial_evaluator>::poly_polynomial_evaluator;
    };
    struct interpolator_t : poly_interpolator<poly_monomial_evaluator> {
        using poly_interpolator<poly_monomial_evaluator>::poly_interpolator;
    };
    struct evaluator_t : poly_point_evaluator<kernel_t::polynomial_finder_t, arith_literal_table,
                                              kernel_t::literal_maker_t, expr_pool, hole_finder> {
        using poly_point_evaluator<kernel_t::polynomial_finder_t, arith_literal_table, kernel_t::literal_maker_t,
                                   expr_pool, hole_finder>::poly_point_evaluator;
    };
    struct conditions_t : poly_condition_evaluator<evaluator_t, arith_literal_table> {
        using poly_condition_evaluator<evaluator_t, arith_literal_table>::poly_condition_evaluator;
    };
    struct pw_evaluator_t : pw_evaluator<evaluator_t, conditions_t> {
        using pw_evaluator<evaluator_t, conditions_t>::pw_evaluator;
    };

    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    using interpolations_base_t =
        poly_interpolation_hypotheses<sample_finder_t, interpolator_t, polynomial_evaluator_t, kernel_t::renderer_t>;
    struct interpolations_t : interpolations_base_t {
        using interpolations_base_t::interpolations_base_t;
    };
    using splits_base_t = poly_split_hypotheses<sample_finder_t, interpolator_t, polynomial_evaluator_t,
                                                kernel_t::renderer_t, expr_cost_measurer, kernel_t::literal_maker_t,
                                                expr_pool>;
    struct splits_t : splits_base_t {
        using splits_base_t::splits_base_t;
    };
    using residues_base_t = poly_residue_hypotheses<sample_finder_t, interpolator_t, polynomial_evaluator_t,
                                                    kernel_t::renderer_t, kernel_t::literal_maker_t, expr_pool>;
    struct residues_t : residues_base_t {
        using residues_base_t::residues_base_t;
    };
    struct constants_t : pw_constant_hypotheses<expr_cost_measurer> {
        using pw_constant_hypotheses<expr_cost_measurer>::pw_constant_hypotheses;
    };
    using hypotheses_base_t = pw_combined_proposer<
        constants_t,
        interpolations_t,
        splits_t,
        residues_t>;
    struct hypotheses_t : hypotheses_base_t {
        using hypotheses_base_t::hypotheses_base_t;
    };

    poly_fit_hypotheses_manifest(kernel_t& kernel,
                                 const std::vector<std::string>& variables,
                                 const poly_fit_limits& fit_limits,
                                 pw_symbols symbols,
                                 uint32_t point_symbol,
                                 uint32_t less_symbol);

    std::vector<uint32_t> variables_;
    uint32_t equal_symbol_;
    uint32_t modulo_symbol_;
    converter_t converter_;
    sample_finder_t sample_finder_;
    poly_monomial_evaluator monomial_evaluator_;
    polynomial_evaluator_t polynomial_evaluator_;
    interpolator_t interpolator_;
    evaluator_t evaluator_;
    conditions_t conditions_;
    pw_evaluator_t pw_evaluator_;
    constants_t constants_;
    interpolations_t interpolations_;
    splits_t splits_;
    residues_t residues_;
    hypotheses_t hypotheses_;
private:
    static std::vector<uint32_t> intern_variables(kernel_t& kernel, const std::vector<std::string>& variables);
};

#endif
