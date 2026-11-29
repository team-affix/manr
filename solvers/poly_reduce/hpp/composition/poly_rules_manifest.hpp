#ifndef POLY_RULES_MANIFEST_HPP
#define POLY_RULES_MANIFEST_HPP

#include <cstddef>
#include <cstdint>
#include <vector>
#include "composition/poly_kernel_manifest.hpp"
#include "infrastructure/arith_linear_solver.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/hole_scope_detector.hpp"
#include "infrastructure/combined_detector.hpp"
#include "infrastructure/subterm_detector.hpp"
#include "rules/poly_collector.hpp"
#include "rules/poly_component_splitter.hpp"
#include "rules/poly_factor_detector.hpp"
#include "rules/poly_hole_binder.hpp"
#include "rules/poly_horner_detector.hpp"
#include "rules/poly_like_terms.hpp"
#include "rules/poly_local_rules.hpp"
#include "rules/poly_power_detector.hpp"
#include "rules/rat_fraction_combiner.hpp"
#include "rules/rat_hole_binder.hpp"
#include "rules/rat_quotient_canceller.hpp"
#include "value_objects/rat_symbols.hpp"

// The full polynomial rule set over a kernel: the low-level local rules, every detector, and the cancelling and
// combining of quotients of polynomials (`rational`), applied at every position; the hole binder, applied to the whole
// expression (a binding substitutes everywhere), and the quotient hole binder, at every subterm holding all of its
// holes. The binders read a hole `?k` as the variable `hole_k` (`hole_symbols_`, interned once here). `rules_` is what
// a search injects; another solver that reduces polynomials borrows `local_rules_t` into its own local rules.
struct poly_rules_manifest {
    using kernel_t = poly_kernel_manifest;
    static constexpr size_t k_hole_symbols = 8;

    // ---- support: what the rules use (the quotient symbol, the hole symbols, `arith_linear_solver`) ----

    // ---- rules: add a rule's type here, then to `local_rules_t` (every position) or `root_rules_t` (the root) ----
    struct low_level_t : poly_local_rules<arith_literal_table, kernel_t::literal_maker_t, expr_pool> {
        using poly_local_rules<arith_literal_table, kernel_t::literal_maker_t, expr_pool>::poly_local_rules;
    };
    using collector_base_t = poly_collector<kernel_t::polynomial_finder_t, kernel_t::renderer_t,
                                            poly_render_cost_measurer, expr_cost_measurer>;
    struct collector_t : collector_base_t {
        using collector_base_t::collector_base_t;
    };
    struct horner_t : poly_horner_detector<kernel_t::polynomial_finder_t, kernel_t::horner_t, expr_cost_measurer> {
        using poly_horner_detector<kernel_t::polynomial_finder_t, kernel_t::horner_t, expr_cost_measurer>::poly_horner_detector;
    };
    using factor_base_t = poly_factor_detector<kernel_t::polynomial_finder_t, poly_division_screener,
                                               kernel_t::quotient_finder_t, kernel_t::linear_factors_t,
                                               kernel_t::renderer_t, poly_render_cost_measurer, expr_pool,
                                               expr_cost_measurer>;
    struct factor_t : factor_base_t {
        using factor_base_t::factor_base_t;
    };
    using power_base_t = poly_power_detector<kernel_t::polynomial_finder_t, kernel_t::roots_t, kernel_t::renderer_t,
                                             poly_render_cost_measurer, expr_pool, kernel_t::literal_maker_t,
                                             expr_cost_measurer>;
    struct power_t : power_base_t {
        using power_base_t::power_base_t;
    };
    struct splitter_t
        : poly_component_splitter<kernel_t::polynomial_finder_t, kernel_t::renderer_t, expr_pool, kernel_t::literal_maker_t> {
        using poly_component_splitter<kernel_t::polynomial_finder_t, kernel_t::renderer_t, expr_pool,
                                      kernel_t::literal_maker_t>::poly_component_splitter;
    };
    struct like_terms_t
        : poly_like_terms<kernel_t::polynomial_finder_t, arith_literal_table, expr_pool, kernel_t::literal_maker_t,
                          expr_cost_measurer> {
        using poly_like_terms<kernel_t::polynomial_finder_t, arith_literal_table, expr_pool, kernel_t::literal_maker_t,
                              expr_cost_measurer>::poly_like_terms;
    };
    using quotients_base_t = rat_quotient_canceller<kernel_t::polynomial_finder_t, kernel_t::quotient_finder_t,
                                                    kernel_t::gcd_finder_t, kernel_t::renderer_t, expr_pool,
                                                    expr_cost_measurer>;
    struct quotients_t : quotients_base_t {
        using quotients_base_t::quotients_base_t;
    };
    using fractions_base_t = rat_fraction_combiner<kernel_t::polynomial_finder_t, poly_adder, poly_subtractor,
                                                   kernel_t::multiplier_t, kernel_t::exponentiator_t,
                                                   kernel_t::quotient_finder_t, kernel_t::gcd_finder_t,
                                                   arith_literal_table, kernel_t::renderer_t, expr_pool,
                                                   expr_cost_measurer>;
    struct fractions_t : fractions_base_t {
        using fractions_base_t::fractions_base_t;
    };
    using holes_base_t = poly_hole_binder<kernel_t::polynomial_finder_t, kernel_t::renderer_t,
                                          poly_render_cost_measurer, poly_adder, kernel_t::multiplier_t,
                                          kernel_t::exponentiator_t, kernel_t::quotient_finder_t, kernel_t::roots_t,
                                          poly_degree_splitter, expr_pool, expr_pool, expr_cost_measurer,
                                          arith_linear_solver, hole_finder>;
    struct holes_t : holes_base_t {
        using holes_base_t::holes_base_t;
    };
    using quotient_holes_base_t = rat_hole_binder<kernel_t::polynomial_finder_t, kernel_t::quotient_finder_t,
                                                  arith_linear_solver,
                                                  kernel_t::renderer_t, expr_pool, expr_cost_measurer>;
    struct quotient_holes_t : quotient_holes_base_t {
        using quotient_holes_base_t::quotient_holes_base_t;
    };
    // the quotient hole binder at every subterm holding all of its holes (a quotient inside a sum)
    struct quotient_hole_scopes_t : hole_scope_detector<quotient_holes_t, expr_pool> {
        using hole_scope_detector<quotient_holes_t, expr_pool>::hole_scope_detector;
    };

    // ---- the rule lists ----
    using local_rules_base_t = combined_detector<
        low_level_t,
        collector_t,
        horner_t,
        factor_t,
        power_t,
        splitter_t,
        like_terms_t,
        quotients_t,
        fractions_t>;
    struct local_rules_t : local_rules_base_t {
        using local_rules_base_t::local_rules_base_t;
    };
    using root_rules_base_t = combined_detector<
        holes_t,
        quotient_hole_scopes_t>;
    struct root_rules_t : root_rules_base_t {
        using root_rules_base_t::root_rules_base_t;
    };
    struct subterms_t : subterm_detector<local_rules_t, expr_pool> {
        using subterm_detector<local_rules_t, expr_pool>::subterm_detector;
    };
    struct rules_t : combined_detector<subterms_t, root_rules_t> {
        using combined_detector<subterms_t, root_rules_t>::combined_detector;
    };

    poly_rules_manifest(kernel_t& kernel);

    // support
    rat_symbols rat_symbols_;
    std::vector<uint32_t> hole_symbols_;
    arith_linear_solver linear_solver_;
    // rules
    low_level_t low_level_;
    collector_t collector_;
    horner_t horner_;
    factor_t factor_;
    power_t power_;
    splitter_t splitter_;
    like_terms_t like_terms_;
    quotients_t quotients_;
    fractions_t fractions_;
    holes_t holes_;
    quotient_holes_t quotient_holes_;
    quotient_hole_scopes_t quotient_hole_scopes_;
    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
};

#endif
