#ifndef SEQ_FIT_RULES_MANIFEST_HPP
#define SEQ_FIT_RULES_MANIFEST_HPP

#include <cstdint>
#include <string>
#include <vector>
#include "composition/poly_fit_hypotheses_manifest.hpp"
#include "composition/poly_kernel_manifest.hpp"
#include "composition/poly_rules_manifest.hpp"
#include "composition/pw_fit_rules_manifest.hpp"
#include "hypotheses/num_prime_hypotheses.hpp"
#include "hypotheses/seq_recurrence_hypotheses.hpp"
#include "infrastructure/abs_applying_evaluator.hpp"
#include "infrastructure/arith_linear_solver.hpp"
#include "infrastructure/abs_binder_counter.hpp"
#include "infrastructure/abs_body_finder.hpp"
#include "infrastructure/abs_function_maker.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/hole_scope_detector.hpp"
#include "infrastructure/num_evaluator.hpp"
#include "infrastructure/num_nth_prime_finder.hpp"
#include "infrastructure/num_primality_finder.hpp"
#include "infrastructure/num_prime_store.hpp"
#include "infrastructure/num_sieve_extender.hpp"
#include "infrastructure/poly_condition_evaluator.hpp"
#include "infrastructure/combined_detector.hpp"
#include "infrastructure/pw_evaluator.hpp"
#include "infrastructure/pw_combined_proposer.hpp"
#include "infrastructure/seq_evaluator.hpp"
#include "infrastructure/subterm_detector.hpp"
#include "rules/abs_binder_merger.hpp"
#include "rules/poly_atom_unifier.hpp"
#include "rules/seq_open_list_reader.hpp"
#include "rules/seq_linear_closer.hpp"
#include "rules/seq_power_closer.hpp"
#include "rules/seq_power_merger.hpp"
#include "rules/seq_unfolder.hpp"
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/num_symbols.hpp"
#include "value_objects/poly_fit_limits.hpp"
#include "value_objects/poly_sample.hpp"
#include "value_objects/pw_symbols.hpp"
#include "value_objects/seq_symbols.hpp"

// The rules for fitting integer sequences (data over one index variable), on a polynomial kernel: everything
// polynomial fitting does (`fit_`), plus the recurrences of order 1 to 3 read off consecutive terms, whose steps go to
// polynomial fitting over the index `#0` and the previous terms `#1` to `#3` (`first_steps_` to `third_steps_`, or
// without the index when the data is one step short, `first_free_steps_` to `third_free_steps_`), and
// the closing rule that turns a geometric recurrence into a power. The evaluator runs recurrences and powers and
// leaves the rest to the polynomial evaluator, and chains of binders merge into one `lams`. A piecewise is a
// function of the index: what replaces its catch-all is closed over it, `lam(b)` with the index `#0` in b, and a
// function is applied to the input when evaluated. An open-ended list (`cons(0, cons(1, ..., ?0))`) is read at the
// root as the infinite list of a sequence, `tabulate` of its data, and the infinite list of a recurrence closes into
// `unfold`. `rules_` is what a search injects and `initial_` is where it starts.
struct seq_fit_rules_manifest {
    using kernel_t = poly_kernel_manifest;
    // ---- support: what the hypotheses and rules use ----
    using fit_t = poly_fit_hypotheses_manifest;
    struct binder_counter_t : abs_binder_counter<arith_literal_table> {
        using abs_binder_counter<arith_literal_table>::abs_binder_counter;
    };
    struct body_finder_t : abs_body_finder<binder_counter_t> {
        using abs_body_finder<binder_counter_t>::abs_body_finder;
    };
    struct function_maker_t : abs_function_maker<kernel_t::literal_maker_t, expr_pool> {
        using abs_function_maker<kernel_t::literal_maker_t, expr_pool>::abs_function_maker;
    };
    using evaluator_base_t = seq_evaluator<fit_t::evaluator_t, fit_t::evaluator_t, body_finder_t, arith_literal_table,
                                           kernel_t::literal_maker_t, expr_pool>;
    struct evaluator_t : evaluator_base_t {
        using evaluator_base_t::evaluator_base_t;
    };
    struct conditions_t : poly_condition_evaluator<evaluator_t, arith_literal_table> {
        using poly_condition_evaluator<evaluator_t, arith_literal_table>::poly_condition_evaluator;
    };
    struct body_evaluator_t : pw_evaluator<evaluator_t, conditions_t> {
        using pw_evaluator<evaluator_t, conditions_t>::pw_evaluator;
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
    using numbers_base_t = num_evaluator<body_evaluator_t, arith_literal_table, kernel_t::literal_maker_t,
                                         nth_prime_finder_t, primality_finder_t>;
    struct numbers_t : numbers_base_t {
        using numbers_base_t::numbers_base_t;
    };
    struct applying_t : abs_applying_evaluator<binder_counter_t, numbers_t> {
        using abs_applying_evaluator<binder_counter_t, numbers_t>::abs_applying_evaluator;
    };
    struct pw_evaluator_t : pw_evaluator<applying_t, conditions_t> {
        using pw_evaluator<applying_t, conditions_t>::pw_evaluator;
    };

    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    using recurrences_base_t = seq_recurrence_hypotheses<arith_literal_table, fit_t::converter_t,
                                                         fit_t::interpolations_t, fit_t::converter_t,
                                                         fit_t::interpolations_t, kernel_t::literal_maker_t, expr_pool,
                                                         fit_t::evaluator_t>;
    struct recurrences_t : recurrences_base_t {
        using recurrences_base_t::recurrences_base_t;
    };
    using primes_base_t = num_prime_hypotheses<arith_literal_table, nth_prime_finder_t, primality_finder_t, expr_pool>;
    struct primes_t : primes_base_t {
        using primes_base_t::primes_base_t;
    };
    using hypotheses_base_t = pw_combined_proposer<
        fit_t::hypotheses_t,
        recurrences_t,
        recurrences_t,
        recurrences_t,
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
    struct closer_t : seq_power_closer<body_finder_t, kernel_t::polynomial_finder_t, arith_literal_table,
                                       kernel_t::literal_maker_t, expr_pool> {
        using seq_power_closer<body_finder_t, kernel_t::polynomial_finder_t, arith_literal_table, kernel_t::literal_maker_t,
                               expr_pool>::seq_power_closer;
    };
    using linear_closer_base_t = seq_linear_closer<body_finder_t, kernel_t::polynomial_finder_t, arith_literal_table,
                                                   kernel_t::literal_maker_t, expr_pool, arith_linear_solver,
                                                   expr_cost_measurer>;
    struct linear_closer_t : linear_closer_base_t {
        using linear_closer_base_t::linear_closer_base_t;
    };
    struct merger_t : abs_binder_merger<binder_counter_t, kernel_t::literal_maker_t, expr_pool> {
        using abs_binder_merger<binder_counter_t, kernel_t::literal_maker_t, expr_pool>::abs_binder_merger;
    };
    struct unfolder_t : seq_unfolder<body_finder_t, expr_pool> {
        using seq_unfolder<body_finder_t, expr_pool>::seq_unfolder;
    };
    struct open_lists_t
        : seq_open_list_reader<arith_literal_table, hole_finder, kernel_t::literal_maker_t, expr_pool> {
        using seq_open_list_reader<arith_literal_table, hole_finder, kernel_t::literal_maker_t,
                                   expr_pool>::seq_open_list_reader;
    };
    struct power_merger_t : seq_power_merger<arith_literal_table, kernel_t::literal_maker_t, expr_pool,
                                             expr_cost_measurer> {
        using seq_power_merger<arith_literal_table, kernel_t::literal_maker_t, expr_pool,
                               expr_cost_measurer>::seq_power_merger;
    };
    using atoms_base_t = poly_atom_unifier<kernel_t::polynomial_finder_t, poly_subtractor, kernel_t::quotient_finder_t,
                                           kernel_t::renderer_t, expr_pool, expr_pool, expr_cost_measurer,
                                           hole_finder>;
    struct atoms_t : atoms_base_t {
        using atoms_base_t::atoms_base_t;
    };
    // the atom unifier at every subterm holding all of its holes (`exp(2, n) - exp(?0, n)` inside a lambda)
    struct atom_scopes_t : hole_scope_detector<atoms_t, expr_pool> {
        using hole_scope_detector<atoms_t, expr_pool>::hole_scope_detector;
    };

    // ---- the rule lists ----
    using local_rules_base_t = combined_detector<
        piecewise_t::binder_t,
        piecewise_t::absorber_t,
        closer_t,
        linear_closer_t,
        unfolder_t,
        merger_t,
        poly_rules_manifest::local_rules_t,
        power_merger_t>;
    struct local_rules_t : local_rules_base_t {
        using local_rules_base_t::local_rules_base_t;
    };
    using root_rules_base_t = combined_detector<
        open_lists_t,
        atom_scopes_t>;
    struct root_rules_t : root_rules_base_t {
        using root_rules_base_t::root_rules_base_t;
    };
    struct subterms_t : subterm_detector<local_rules_t, expr_pool> {
        using subterm_detector<local_rules_t, expr_pool>::subterm_detector;
    };
    struct rules_t : combined_detector<subterms_t, root_rules_t> {
        using combined_detector<subterms_t, root_rules_t>::combined_detector;
    };

    seq_fit_rules_manifest(kernel_t& kernel,
                           const std::vector<poly_sample>& samples,
                           const poly_fit_limits& fit_limits);

    poly_rules_manifest poly_rules_;
    pw_symbols pw_symbols_;
    abs_symbols abs_symbols_;
    seq_symbols seq_symbols_;
    num_symbols num_symbols_;
    uint32_t point_symbol_;
    uint32_t less_symbol_;
    fit_t fit_;
    fit_t first_steps_;
    fit_t second_steps_;
    fit_t third_steps_;
    fit_t first_free_steps_;
    fit_t second_free_steps_;
    fit_t third_free_steps_;
    num_prime_store prime_store_;
    sieve_extender_t sieve_extender_;
    nth_prime_finder_t nth_prime_finder_;
    primality_finder_t primality_finder_;
    binder_counter_t binder_counter_;
    body_finder_t body_finder_;
    function_maker_t function_maker_;
    evaluator_t evaluator_;
    conditions_t conditions_;
    body_evaluator_t body_evaluator_;
    numbers_t numbers_;
    applying_t applying_;
    pw_evaluator_t pw_evaluator_;
    recurrences_t first_order_;
    recurrences_t second_order_;
    recurrences_t third_order_;
    primes_t primes_;
    hypotheses_t hypotheses_;
    // rules
    piecewise_t piecewise_;
    closer_t closer_;
    arith_linear_solver linear_solver_;
    linear_closer_t linear_closer_;
    unfolder_t unfolder_;
    merger_t merger_;
    open_lists_t open_lists_;
    power_merger_t power_merger_;
    // constructed last: the atom unifier interns its placeholder symbols, and interning order is behavior
    atoms_t atoms_;
    atom_scopes_t atom_scopes_;
    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
    const expr* initial_;
private:
    static std::vector<uint32_t> intern_numbered(kernel_t& kernel, const std::string& prefix, size_t count);
};

#endif
