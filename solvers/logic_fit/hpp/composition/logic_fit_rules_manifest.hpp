#ifndef LOGIC_FIT_RULES_MANIFEST_HPP
#define LOGIC_FIT_RULES_MANIFEST_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "composition/poly_kernel_manifest.hpp"
#include "composition/pw_fit_rules_manifest.hpp"
#include "hypotheses/logic_bidecomposition_hypotheses.hpp"
#include "hypotheses/logic_cover_hypotheses.hpp"
#include "hypotheses/logic_decomposition_hypotheses.hpp"
#include "hypotheses/logic_parity_hypotheses.hpp"
#include "hypotheses/logic_primitive_hypotheses.hpp"
#include "hypotheses/pw_constant_hypotheses.hpp"
#include "infrastructure/abs_applying_evaluator.hpp"
#include "infrastructure/abs_binder_counter.hpp"
#include "infrastructure/abs_function_maker.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/hole_collector.hpp"
#include "infrastructure/logic_condition_evaluator.hpp"
#include "infrastructure/logic_connective_evaluator.hpp"
#include "infrastructure/logic_cover_finder.hpp"
#include "infrastructure/logic_evaluator.hpp"
#include "infrastructure/logic_leaf_condition_evaluator.hpp"
#include "infrastructure/logic_parity_solver.hpp"
#include "infrastructure/logic_point_maker.hpp"
#include "infrastructure/logic_table_finder.hpp"
#include "infrastructure/poly_sample_converter.hpp"
#include "infrastructure/combined_detector.hpp"
#include "infrastructure/pw_evaluator.hpp"
#include "infrastructure/pw_combined_proposer.hpp"
#include "infrastructure/subterm_detector.hpp"
#include "rules/logic_formula_refitter.hpp"
#include "rules/logic_simplifier.hpp"
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/logic_symbols.hpp"
#include "value_objects/poly_sample.hpp"
#include "value_objects/pw_symbols.hpp"

// The rules for fitting boolean functions to truth-table data over `arity` inputs, on a polynomial kernel (for its
// pool, literals and printer). A piecewise is a function of its inputs, so what replaces its catch-all is `lam(b)` or
// `lams(arity, b)`, the first input `#(arity-1)` and the last `#0` in b. The samples (inputs and outputs of 0s and 1s)
// become a piecewise with an open catch-all; the piecewise rules bind it to constants, parities
// (`logic_parity_hypotheses`), factored sums of products (`logic_cover_hypotheses`), primitives
// (`logic_primitive_hypotheses`), compositions of a primitive with an input (`logic_decomposition_hypotheses`) and
// compositions of any depth by bi-decomposition (`logic_bidecomposition_hypotheses`), and drop the branches they
// reproduce. The laws of Boolean algebra simplify any formula structurally, at any width
// (`logic_simplifier`), and any Boolean subformula is also refitted from its truth table by the leaf detectors and
// bi-decomposition (`logic_formula_refitter`, bounded in width), its holes as don't cares. `rules_` is what a search
// injects and `initial_` is where it starts.
struct logic_fit_rules_manifest {
    using kernel_t = poly_kernel_manifest;
    // ---- support: what the hypotheses and rules use ----
    struct converter_t : poly_sample_converter<kernel_t::literal_maker_t, expr_pool> {
        using poly_sample_converter<kernel_t::literal_maker_t, expr_pool>::poly_sample_converter;
    };
    struct leaf_conditions_t : logic_leaf_condition_evaluator<arith_literal_table> {
        using logic_leaf_condition_evaluator<arith_literal_table>::logic_leaf_condition_evaluator;
    };
    struct conditions_t : logic_condition_evaluator<leaf_conditions_t, logic_connective_evaluator> {
        using logic_condition_evaluator<leaf_conditions_t, logic_connective_evaluator>::logic_condition_evaluator;
    };
    struct evaluator_t : logic_evaluator<conditions_t, kernel_t::literal_maker_t> {
        using logic_evaluator<conditions_t, kernel_t::literal_maker_t>::logic_evaluator;
    };
    struct binder_counter_t : abs_binder_counter<arith_literal_table> {
        using abs_binder_counter<arith_literal_table>::abs_binder_counter;
    };
    struct applying_t : abs_applying_evaluator<binder_counter_t, evaluator_t> {
        using abs_applying_evaluator<binder_counter_t, evaluator_t>::abs_applying_evaluator;
    };
    struct pw_evaluator_t : pw_evaluator<applying_t, conditions_t> {
        using pw_evaluator<applying_t, conditions_t>::pw_evaluator;
    };
    struct function_maker_t : abs_function_maker<kernel_t::literal_maker_t, expr_pool> {
        using abs_function_maker<kernel_t::literal_maker_t, expr_pool>::abs_function_maker;
    };
    struct point_maker_t : logic_point_maker<kernel_t::literal_maker_t, expr_pool> {
        using logic_point_maker<kernel_t::literal_maker_t, expr_pool>::logic_point_maker;
    };
    struct table_finder_t : logic_table_finder<arith_literal_table> {
        using logic_table_finder<arith_literal_table>::logic_table_finder;
    };

    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    struct constants_t : pw_constant_hypotheses<expr_cost_measurer> {
        using pw_constant_hypotheses<expr_cost_measurer>::pw_constant_hypotheses;
    };
    struct parities_t : logic_parity_hypotheses<table_finder_t, logic_parity_solver, expr_pool> {
        using logic_parity_hypotheses<table_finder_t, logic_parity_solver, expr_pool>::logic_parity_hypotheses;
    };
    struct covers_t : logic_cover_hypotheses<table_finder_t, logic_cover_finder, expr_pool> {
        using logic_cover_hypotheses<table_finder_t, logic_cover_finder, expr_pool>::logic_cover_hypotheses;
    };
    struct primitives_t : logic_primitive_hypotheses<table_finder_t, logic_connective_evaluator, expr_pool> {
        using logic_primitive_hypotheses<table_finder_t, logic_connective_evaluator, expr_pool>::logic_primitive_hypotheses;
    };
    struct inner_t : pw_combined_proposer<parities_t, primitives_t> {
        using pw_combined_proposer<parities_t, primitives_t>::pw_combined_proposer;
    };
    struct decompositions_t : logic_decomposition_hypotheses<table_finder_t, inner_t, kernel_t::literal_maker_t,
                                                             point_maker_t, expr_pool> {
        using logic_decomposition_hypotheses<table_finder_t, inner_t, kernel_t::literal_maker_t, point_maker_t,
                                             expr_pool>::logic_decomposition_hypotheses;
    };
    struct leaves_t : pw_combined_proposer<parities_t, covers_t, primitives_t> {
        using pw_combined_proposer<parities_t, covers_t, primitives_t>::pw_combined_proposer;
    };
    struct compositions_t : logic_bidecomposition_hypotheses<leaves_t, table_finder_t, conditions_t, expr_cost_measurer,
                                                             kernel_t::literal_maker_t, point_maker_t, expr_pool> {
        using logic_bidecomposition_hypotheses<leaves_t, table_finder_t, conditions_t, expr_cost_measurer,
                                               kernel_t::literal_maker_t, point_maker_t,
                                               expr_pool>::logic_bidecomposition_hypotheses;
    };
    using hypotheses_base_t = pw_combined_proposer<
        constants_t,
        parities_t,
        covers_t,
        primitives_t,
        decompositions_t,
        compositions_t>;
    struct hypotheses_t : hypotheses_base_t {
        using hypotheses_base_t::hypotheses_base_t;
    };

    // ---- rules: add a rule's type here, then to `local_rules_t` (every position) or `root_rules_t` (the root) ----
    struct piecewise_t : pw_fit_rules_manifest<hypotheses_t, pw_evaluator_t, function_maker_t, arith_literal_table,
                                               kernel_t::literal_maker_t> {
        using pw_fit_rules_manifest<hypotheses_t, pw_evaluator_t, function_maker_t,
                                    arith_literal_table, kernel_t::literal_maker_t>::pw_fit_rules_manifest;
    };
    struct refits_t : pw_combined_proposer<leaves_t, compositions_t> {
        using pw_combined_proposer<leaves_t, compositions_t>::pw_combined_proposer;
    };
    struct refitter_t : logic_formula_refitter<expr_cost_measurer, conditions_t, refits_t, arith_literal_table,
                                               hole_collector, kernel_t::literal_maker_t, point_maker_t, expr_pool> {
        using logic_formula_refitter<expr_cost_measurer, conditions_t, refits_t, arith_literal_table, hole_collector,
                                     kernel_t::literal_maker_t, point_maker_t, expr_pool>::logic_formula_refitter;
    };
    struct simplifier_t : logic_simplifier<arith_literal_table, kernel_t::literal_maker_t, expr_pool> {
        using logic_simplifier<arith_literal_table, kernel_t::literal_maker_t, expr_pool>::logic_simplifier;
    };

    // ---- the rule lists ----
    using local_rules_base_t = combined_detector<
        piecewise_t::binder_t,
        piecewise_t::absorber_t,
        simplifier_t,
        refitter_t>;
    struct local_rules_t : local_rules_base_t {
        using local_rules_base_t::local_rules_base_t;
    };
    struct root_rules_t : combined_detector<> {
        using combined_detector<>::combined_detector;
    };
    struct subterms_t : subterm_detector<local_rules_t, expr_pool> {
        using subterm_detector<local_rules_t, expr_pool>::subterm_detector;
    };
    struct rules_t : combined_detector<subterms_t, root_rules_t> {
        using combined_detector<subterms_t, root_rules_t>::combined_detector;
    };

    logic_fit_rules_manifest(kernel_t& kernel, size_t arity, const std::vector<poly_sample>& samples);

    pw_symbols pw_symbols_;
    abs_symbols abs_symbols_;
    logic_symbols logic_symbols_;
    uint32_t point_symbol_;
    std::vector<uint32_t> variables_;
    converter_t converter_;
    logic_connective_evaluator connective_evaluator_;
    leaf_conditions_t leaf_conditions_;
    conditions_t conditions_;
    evaluator_t evaluator_;
    binder_counter_t binder_counter_;
    applying_t applying_;
    pw_evaluator_t pw_evaluator_;
    function_maker_t function_maker_;
    point_maker_t point_maker_;
    hole_collector hole_collector_;
    table_finder_t table_finder_;
    constants_t constants_;
    logic_parity_solver parity_solver_;
    parities_t parities_;
    logic_cover_finder cover_finder_;
    covers_t covers_;
    primitives_t primitives_;
    inner_t inner_;
    decompositions_t decompositions_;
    leaves_t leaves_;
    compositions_t compositions_;
    hypotheses_t hypotheses_;
    // rules
    piecewise_t piecewise_;
    simplifier_t simplifier_;
    refits_t refits_;
    refitter_t refitter_;

    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
    const expr* initial_;
private:
    static std::vector<uint32_t> intern_inputs(kernel_t& kernel, size_t arity);
};

#endif
