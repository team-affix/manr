#ifndef POLY_FIT_RULES_MANIFEST_HPP
#define POLY_FIT_RULES_MANIFEST_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "composition/logic_fit_hypotheses_manifest.hpp"
#include "composition/poly_fit_hypotheses_manifest.hpp"
#include "composition/poly_kernel_manifest.hpp"
#include "composition/poly_rules_manifest.hpp"
#include "composition/pw_fit_rules_manifest.hpp"
#include "hypotheses/logic_condition_hypotheses.hpp"
#include "hypotheses/num_prime_hypotheses.hpp"
#include "hypotheses/poly_iteration_hypotheses.hpp"
#include "hypotheses/pw_guarded_hypotheses.hpp"
#include "infrastructure/abs_applying_evaluator.hpp"
#include "infrastructure/abs_binder_counter.hpp"
#include "infrastructure/abs_bound_counter.hpp"
#include "infrastructure/abs_evaluator.hpp"
#include "infrastructure/abs_function_maker.hpp"
#include "infrastructure/abs_index_maker.hpp"
#include "infrastructure/abs_index_shifter.hpp"
#include "infrastructure/abs_index_table.hpp"
#include "infrastructure/abs_reducer.hpp"
#include "infrastructure/abs_substituter.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/logic_condition_evaluator.hpp"
#include "infrastructure/logic_connective_evaluator.hpp"
#include "infrastructure/num_condition_atom_proposer.hpp"
#include "infrastructure/num_condition_evaluator.hpp"
#include "infrastructure/num_evaluator.hpp"
#include "infrastructure/num_nth_prime_finder.hpp"
#include "infrastructure/num_primality_finder.hpp"
#include "infrastructure/num_prime_store.hpp"
#include "infrastructure/num_sieve_extender.hpp"
#include "infrastructure/combined_detector.hpp"
#include "infrastructure/pw_assembler.hpp"
#include "infrastructure/pw_evaluator.hpp"
#include "infrastructure/pw_combined_proposer.hpp"
#include "infrastructure/subterm_detector.hpp"
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/logic_symbols.hpp"
#include "value_objects/num_symbols.hpp"
#include "value_objects/poly_fit_limits.hpp"
#include "value_objects/poly_sample.hpp"
#include "value_objects/pw_symbols.hpp"

// The rules for fitting polynomial data, over a kernel: the samples become a piecewise with an open catch-all; the
// piecewise rules bind it to what `fit_` proposes (constants, interpolated polynomials, and piecewise polynomials split
// over intervals of one variable, periodic over residues, and over one variable a polynomial iterated with a helper,
// `let(lam(g(#0)), app(#0, app(#0, #1)))`) and drop the branches they reproduce; and the full polynomial rule set
// compresses whatever polynomial results, all at every position. Expressions are evaluated through the abstraction
// reducer, so helpers reduce to polynomials before the polynomial evaluator sees them. The detectors read keys of
// `arity` coordinates and fit in `#(arity-1)` ... `#0`. A piecewise is a function of its keys: what replaces its
// catch-all is closed over that piecewise's own inputs (`lam(b)` or `lams(k, b)`, k read from its keys), and once no
// case is left the piecewise is that function. Evaluating a function at an input applies it. `rules_` is what a search
// injects and `initial_` is where it starts.
// The most atoms a region condition combines (the placeholder inputs of its truth table).
constexpr size_t k_poly_condition_atoms = 6;

struct poly_fit_rules_manifest {
    using kernel_t = poly_kernel_manifest;
    // ---- support: what the hypotheses and rules use ----
    using fit_t = poly_fit_hypotheses_manifest;
    struct index_maker_t : abs_index_maker<symbol_table, expr_pool, abs_index_table, abs_index_table, abs_index_table> {
        using abs_index_maker<symbol_table, expr_pool, abs_index_table, abs_index_table,
                              abs_index_table>::abs_index_maker;
    };
    struct binder_counter_t : abs_binder_counter<arith_literal_table> {
        using abs_binder_counter<arith_literal_table>::abs_binder_counter;
    };
    struct bound_counter_t : abs_bound_counter<binder_counter_t> {
        using abs_bound_counter<binder_counter_t>::abs_bound_counter;
    };
    struct shifter_t : abs_index_shifter<abs_index_table, index_maker_t, bound_counter_t, expr_pool> {
        using abs_index_shifter<abs_index_table, index_maker_t, bound_counter_t, expr_pool>::abs_index_shifter;
    };
    struct substituter_t : abs_substituter<abs_index_table, shifter_t, bound_counter_t, expr_pool> {
        using abs_substituter<abs_index_table, shifter_t, bound_counter_t, expr_pool>::abs_substituter;
    };
    struct reducer_t : abs_reducer<substituter_t, shifter_t, binder_counter_t, kernel_t::literal_maker_t, expr_pool> {
        using abs_reducer<substituter_t, shifter_t, binder_counter_t, kernel_t::literal_maker_t,
                          expr_pool>::abs_reducer;
    };
    struct function_maker_t : abs_function_maker<kernel_t::literal_maker_t, expr_pool> {
        using abs_function_maker<kernel_t::literal_maker_t, expr_pool>::abs_function_maker;
    };
    struct sieve_extender_t : num_sieve_extender<num_prime_store> {
        using num_sieve_extender<num_prime_store>::num_sieve_extender;
    };
    using nth_prime_finder_base_t = num_nth_prime_finder<num_prime_store, num_prime_store, num_prime_store,
                                                         sieve_extender_t, num_prime_store>;
    struct nth_prime_finder_t : nth_prime_finder_base_t {
        using nth_prime_finder_base_t::nth_prime_finder_base_t;
    };
    using primality_finder_base_t = num_primality_finder<num_prime_store, num_prime_store, sieve_extender_t,
                                                         num_prime_store>;
    struct primality_finder_t : primality_finder_base_t {
        using primality_finder_base_t::primality_finder_base_t;
    };
    using numbers_base_t = num_evaluator<fit_t::pw_evaluator_t, arith_literal_table, kernel_t::literal_maker_t,
                                         nth_prime_finder_t, primality_finder_t>;
    struct numbers_t : numbers_base_t {
        using numbers_base_t::numbers_base_t;
    };
    using number_conditions_base_t = num_condition_evaluator<fit_t::conditions_t, numbers_t, arith_literal_table,
                                                             primality_finder_t>;
    struct number_conditions_t : number_conditions_base_t {
        using number_conditions_base_t::number_conditions_base_t;
    };
    struct conditions_t : logic_condition_evaluator<number_conditions_t, logic_connective_evaluator> {
        using logic_condition_evaluator<number_conditions_t, logic_connective_evaluator>::logic_condition_evaluator;
    };
    struct body_t : pw_evaluator<numbers_t, conditions_t> {
        using pw_evaluator<numbers_t, conditions_t>::pw_evaluator;
    };
    struct applying_t : abs_applying_evaluator<binder_counter_t, body_t> {
        using abs_applying_evaluator<binder_counter_t, body_t>::abs_applying_evaluator;
    };
    struct evaluator_t : abs_evaluator<reducer_t, applying_t> {
        using abs_evaluator<reducer_t, applying_t>::abs_evaluator;
    };
    struct pw_evaluator_t : pw_evaluator<evaluator_t, fit_t::conditions_t> {
        using pw_evaluator<evaluator_t, fit_t::conditions_t>::pw_evaluator;
    };

    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    using iterations_base_t = poly_iteration_hypotheses<fit_t::sample_finder_t, fit_t::interpolator_t,
                                                         fit_t::polynomial_evaluator_t, kernel_t::renderer_t,
                                                         poly_integer_root_finder, index_maker_t, expr_pool>;
    struct iterations_t : iterations_base_t {
        using iterations_base_t::iterations_base_t;
    };
    using primes_base_t = num_prime_hypotheses<arith_literal_table, nth_prime_finder_t, primality_finder_t, expr_pool>;
    struct primes_t : primes_base_t {
        using primes_base_t::primes_base_t;
    };
    using atoms_base_t = num_condition_atom_proposer<arith_literal_table, kernel_t::literal_maker_t, expr_pool>;
    struct atoms_t : atoms_base_t {
        using atoms_base_t::atoms_base_t;
    };
    using formulas_t = logic_fit_hypotheses_manifest::hypotheses_t;
    using combinations_base_t =
        logic_condition_hypotheses<atoms_t, conditions_t, logic_connective_evaluator, formulas_t, expr_cost_measurer,
                                   arith_literal_table, kernel_t::literal_maker_t,
                                   logic_fit_hypotheses_manifest::point_maker_t, expr_pool>;
    struct combinations_t : combinations_base_t {
        using combinations_base_t::combinations_base_t;
    };
    struct conditions_union_t : pw_combined_proposer<primes_t, combinations_t> {
        using pw_combined_proposer<primes_t, combinations_t>::pw_combined_proposer;
    };
    struct assembler_t : pw_assembler<expr_pool> {
        using pw_assembler<expr_pool>::pw_assembler;
    };
    using guarded_base_t = pw_guarded_hypotheses<conditions_union_t, atoms_t, fit_t::hypotheses_t, fit_t::interpolations_t, body_t, expr_cost_measurer,
                                                 kernel_t::literal_maker_t, expr_pool, assembler_t>;
    struct guarded_t : guarded_base_t {
        using guarded_base_t::guarded_base_t;
    };
    using hypotheses_base_t = pw_combined_proposer<
        guarded_t,
        iterations_t,
        primes_t>;
    struct hypotheses_t : hypotheses_base_t {
        using hypotheses_base_t::hypotheses_base_t;
    };

    // ---- rules: add a rule's type here, then to `local_rules_t` (every position) or `root_rules_t` (the root) ----
    struct piecewise_t : pw_fit_rules_manifest<hypotheses_t, pw_evaluator_t, function_maker_t, arith_literal_table,
                                               kernel_t::literal_maker_t> {
        using pw_fit_rules_manifest<hypotheses_t, pw_evaluator_t, function_maker_t,
                                    arith_literal_table, kernel_t::literal_maker_t>::pw_fit_rules_manifest;
    };

    // ---- the rule lists ----
    using local_rules_base_t = combined_detector<
        piecewise_t::binder_t,
        piecewise_t::absorber_t,
        poly_rules_manifest::local_rules_t>;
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

    poly_fit_rules_manifest(kernel_t& kernel,
                            size_t arity,
                            const std::vector<poly_sample>& samples,
                            const poly_fit_limits& fit_limits);

    poly_rules_manifest poly_rules_;
    pw_symbols pw_symbols_;
    uint32_t point_symbol_;
    uint32_t less_symbol_;
    fit_t fit_;
    abs_symbols abs_symbols_;
    num_symbols num_symbols_;
    logic_symbols logic_symbols_;
    abs_index_table index_table_;
    index_maker_t index_maker_;
    binder_counter_t binder_counter_;
    bound_counter_t bound_counter_;
    shifter_t shifter_;
    substituter_t substituter_;
    reducer_t reducer_;
    function_maker_t function_maker_;
    num_prime_store prime_store_;
    sieve_extender_t sieve_extender_;
    nth_prime_finder_t nth_prime_finder_;
    primality_finder_t primality_finder_;
    logic_connective_evaluator connective_evaluator_;
    numbers_t numbers_;
    number_conditions_t number_conditions_;
    conditions_t conditions_;
    body_t body_;
    applying_t applying_;
    evaluator_t evaluator_;
    pw_evaluator_t pw_evaluator_;
    iterations_t iterations_;
    primes_t primes_;
    atoms_t atoms_;
    logic_fit_hypotheses_manifest condition_logic_;
    combinations_t combinations_;
    conditions_union_t conditions_union_;
    assembler_t assembler_;
    guarded_t guarded_;
    hypotheses_t hypotheses_;
    // rules
    piecewise_t piecewise_;

    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
    const expr* initial_;
private:
    static std::vector<std::string> name_inputs(size_t arity);
    static std::vector<uint32_t> intern_placeholders(kernel_t& kernel);
};

#endif
