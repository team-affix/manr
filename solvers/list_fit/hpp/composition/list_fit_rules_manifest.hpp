#ifndef LIST_FIT_RULES_MANIFEST_HPP
#define LIST_FIT_RULES_MANIFEST_HPP

#include <cstdint>
#include <vector>
#include "composition/logic_fit_hypotheses_manifest.hpp"
#include "composition/poly_fit_hypotheses_manifest.hpp"
#include "composition/poly_kernel_manifest.hpp"
#include "composition/poly_rules_manifest.hpp"
#include "composition/pw_fit_rules_manifest.hpp"
#include "hypotheses/list_affine_fold_hypotheses.hpp"
#include "hypotheses/list_count_fold_hypotheses.hpp"
#include "hypotheses/list_extremum_fold_hypotheses.hpp"
#include "hypotheses/list_factor_fold_hypotheses.hpp"
#include "hypotheses/list_filter_hypotheses.hpp"
#include "hypotheses/list_fold_hypotheses.hpp"
#include "hypotheses/list_integer_fold_hypotheses.hpp"
#include "hypotheses/list_integer_map_hypotheses.hpp"
#include "hypotheses/list_listed_fold_hypotheses.hpp"
#include "hypotheses/list_map_filter_hypotheses.hpp"
#include "hypotheses/list_map_hypotheses.hpp"
#include "hypotheses/list_product_fold_hypotheses.hpp"
#include "hypotheses/list_reverse_hypotheses.hpp"
#include "hypotheses/list_selection_fold_hypotheses.hpp"
#include "hypotheses/list_sum_fold_hypotheses.hpp"
#include "hypotheses/logic_condition_hypotheses.hpp"
#include "hypotheses/num_prime_hypotheses.hpp"
#include "hypotheses/pw_constant_hypotheses.hpp"
#include "hypotheses/pw_guarded_hypotheses.hpp"
#include "infrastructure/abs_applying_evaluator.hpp"
#include "infrastructure/abs_binder_counter.hpp"
#include "infrastructure/abs_body_finder.hpp"
#include "infrastructure/abs_bound_counter.hpp"
#include "infrastructure/abs_evaluator.hpp"
#include "infrastructure/abs_function_maker.hpp"
#include "infrastructure/abs_index_maker.hpp"
#include "infrastructure/abs_index_shifter.hpp"
#include "infrastructure/abs_index_table.hpp"
#include "infrastructure/abs_reducer.hpp"
#include "infrastructure/abs_substituter.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/hole_scope_detector.hpp"
#include "infrastructure/list_affine_fold_accumulator.hpp"
#include "infrastructure/list_affine_fold_solver.hpp"
#include "infrastructure/list_condition_evaluator.hpp"
#include "infrastructure/list_element_finder.hpp"
#include "infrastructure/list_evaluator.hpp"
#include "infrastructure/list_factor_fold_evaluator.hpp"
#include "infrastructure/list_factor_fold_solver.hpp"
#include "infrastructure/list_maker.hpp"
#include "infrastructure/list_sample_converter.hpp"
#include "infrastructure/list_sum_fold_evaluator.hpp"
#include "infrastructure/list_sum_fold_solver.hpp"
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
#include "infrastructure/symbol_table.hpp"
#include "rules/abs_helper_abstractor.hpp"
#include "rules/list_filter_fuser.hpp"
#include "rules/list_fold_law_rewriter.hpp"
#include "rules/list_fold_map_fuser.hpp"
#include "rules/list_identity_map_remover.hpp"
#include "rules/list_map_fuser.hpp"
#include "rules/list_nil_binder.hpp"
#include "rules/list_reverse_canceller.hpp"
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/list_sample.hpp"
#include "value_objects/list_symbols.hpp"
#include "value_objects/logic_symbols.hpp"
#include "value_objects/num_symbols.hpp"
#include "value_objects/poly_fit_limits.hpp"
#include "value_objects/pw_symbols.hpp"

// The rules for fitting list programs over integer elements, on a polynomial kernel: the samples become a piecewise
// with an open catch-all; the piecewise rules bind it to constants and to the programs the list detectors read off the
// data (`map`, `fold`, `filter`), and drop the branches they reproduce. The generic map and fold detectors read
// elements and results of any domain; beside them, the integer cases (`list_integer_map_hypotheses`,
// `list_integer_fold_hypotheses`, the threshold filter) cover common integer data directly, and the affine, extremum
// (largest or smallest element), product and count fold detectors read folds from whole lists when the data holds no
// tails. The map-filter detector reads a filter composed under a map. The selection and factor fold detectors are the
// generic outer-inner readings (`docs/decomposing-detection.md`): the largest or smallest value, or the product, of an
// unknown inner function of the elements, handed to the element domain beside the extremum and product detectors, and
// the sum fold detector the same for the sum (a count on any condition when the inner function is 0 or 1). The listed
// fold detector reads folds that build lists by enumerating their small steps, and the reverse detector proposes the
// primitive `reverse(#0)`. The list detectors hand the element-level part of the problem to polynomial fitting:
// `element_fit_` over `#0` for map bodies, `step_fit_` over `#0` (the head) and `#1` (the accumulator) for fold steps.
// The full polynomial rule set then compresses the bodies, all at every position, beside the laws of list programs
// (fusion of maps, of filters and of folds over maps, the identity map, reverses cancelling, folds that copy or reverse,
// appending nil); holes where a list goes may be bound to nil; the polynomial hole binder runs at every
// subterm holding all of its holes, such as a map's body. `rules_` is what a search injects and `initial_` is where it
// starts.
// The most atoms a filter condition combines (the placeholder inputs of its truth table).
constexpr size_t k_list_condition_atoms = 6;

struct list_fit_rules_manifest {
    using kernel_t = poly_kernel_manifest;
    // ---- support: what the hypotheses and rules use ----
    using fit_t = poly_fit_hypotheses_manifest;
    struct list_maker_t : list_maker<expr_pool> {
        using list_maker<expr_pool>::list_maker;
    };
    struct binder_counter_t : abs_binder_counter<arith_literal_table> {
        using abs_binder_counter<arith_literal_table>::abs_binder_counter;
    };
    struct body_finder_t : abs_body_finder<binder_counter_t> {
        using abs_body_finder<binder_counter_t>::abs_body_finder;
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
    using number_conditions_base_t = num_condition_evaluator<fit_t::conditions_t, numbers_t,
                                                             arith_literal_table, primality_finder_t>;
    struct number_conditions_t : number_conditions_base_t {
        using number_conditions_base_t::number_conditions_base_t;
    };
    struct conditions_t : logic_condition_evaluator<number_conditions_t, logic_connective_evaluator> {
        using logic_condition_evaluator<number_conditions_t, logic_connective_evaluator>::logic_condition_evaluator;
    };
    struct element_values_t : pw_evaluator<numbers_t, conditions_t> {
        using pw_evaluator<numbers_t, conditions_t>::pw_evaluator;
    };
    using step_numbers_base_t = num_evaluator<fit_t::pw_evaluator_t, arith_literal_table, kernel_t::literal_maker_t,
                                              nth_prime_finder_t, primality_finder_t>;
    struct step_numbers_t : step_numbers_base_t {
        using step_numbers_base_t::step_numbers_base_t;
    };
    using step_number_conditions_base_t = num_condition_evaluator<fit_t::conditions_t, step_numbers_t,
                                                                  arith_literal_table, primality_finder_t>;
    struct step_number_conditions_t : step_number_conditions_base_t {
        using step_number_conditions_base_t::step_number_conditions_base_t;
    };
    struct step_conditions_t : logic_condition_evaluator<step_number_conditions_t, logic_connective_evaluator> {
        using logic_condition_evaluator<step_number_conditions_t, logic_connective_evaluator>::logic_condition_evaluator;
    };
    struct step_values_t : pw_evaluator<step_numbers_t, step_conditions_t> {
        using pw_evaluator<step_numbers_t, step_conditions_t>::pw_evaluator;
    };
    using evaluator_base_t = list_evaluator<list_element_finder, list_maker_t, expr_pool, arith_literal_table,
                                            element_values_t, conditions_t, step_values_t, body_finder_t,
                                            binder_counter_t>;
    struct evaluator_t : evaluator_base_t {
        using evaluator_base_t::evaluator_base_t;
    };
    struct list_conditions_t : list_condition_evaluator<evaluator_t, arith_literal_table> {
        using list_condition_evaluator<evaluator_t, arith_literal_table>::list_condition_evaluator;
    };
    struct applying_t : abs_applying_evaluator<binder_counter_t, evaluator_t> {
        using abs_applying_evaluator<binder_counter_t, evaluator_t>::abs_applying_evaluator;
    };
    struct plain_evaluator_t : pw_evaluator<applying_t, list_conditions_t> {
        using pw_evaluator<applying_t, list_conditions_t>::pw_evaluator;
    };
    // de Bruijn indices and beta-reduction: helpers (`let`, `app`) are reduced away before evaluating, and the laws
    // substitute bodies with them
    struct index_maker_t : abs_index_maker<symbol_table, expr_pool, abs_index_table, abs_index_table, abs_index_table> {
        using abs_index_maker<symbol_table, expr_pool, abs_index_table, abs_index_table,
                              abs_index_table>::abs_index_maker;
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
    struct pw_evaluator_t : abs_evaluator<reducer_t, plain_evaluator_t> {
        using abs_evaluator<reducer_t, plain_evaluator_t>::abs_evaluator;
    };
    struct converter_t : list_sample_converter<list_maker_t, kernel_t::literal_maker_t> {
        using list_sample_converter<list_maker_t, kernel_t::literal_maker_t>::list_sample_converter;
    };

    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    struct constants_t : pw_constant_hypotheses<expr_cost_measurer> {
        using pw_constant_hypotheses<expr_cost_measurer>::pw_constant_hypotheses;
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
    using guarded_base_t = pw_guarded_hypotheses<conditions_union_t, atoms_t, fit_t::hypotheses_t, fit_t::interpolations_t, element_values_t, expr_cost_measurer,
                                                 kernel_t::literal_maker_t, expr_pool, assembler_t>;
    struct guarded_t : guarded_base_t {
        using guarded_base_t::guarded_base_t;
    };
    using element_union_t = guarded_t;
    struct integer_maps_t : list_integer_map_hypotheses<list_element_finder, arith_literal_table, fit_t::converter_t,
                                                        element_union_t, expr_pool> {
        using list_integer_map_hypotheses<list_element_finder, arith_literal_table, fit_t::converter_t,
                                          element_union_t, expr_pool>::list_integer_map_hypotheses;
    };
    struct integer_folds_t
        : list_integer_fold_hypotheses<arith_literal_table, fit_t::converter_t, fit_t::hypotheses_t, expr_pool> {
        using list_integer_fold_hypotheses<arith_literal_table, fit_t::converter_t, fit_t::hypotheses_t,
                                           expr_pool>::list_integer_fold_hypotheses;
    };
    struct maps_t : list_map_hypotheses<list_element_finder, fit_t::hypotheses_t, expr_pool> {
        using list_map_hypotheses<list_element_finder, fit_t::hypotheses_t, expr_pool>::list_map_hypotheses;
    };
    struct folds_t : list_fold_hypotheses<fit_t::hypotheses_t, expr_pool> {
        using list_fold_hypotheses<fit_t::hypotheses_t, expr_pool>::list_fold_hypotheses;
    };
    using affine_folds_base_t =
        list_affine_fold_hypotheses<list_element_finder, arith_literal_table, list_affine_fold_solver,
                                    list_affine_fold_accumulator, kernel_t::renderer_t, kernel_t::literal_maker_t,
                                    expr_pool>;
    struct affine_folds_t : affine_folds_base_t {
        using affine_folds_base_t::affine_folds_base_t;
    };
    struct extremum_folds_t : list_extremum_fold_hypotheses<list_element_finder, arith_literal_table,
                                                            kernel_t::literal_maker_t, expr_pool> {
        using list_extremum_fold_hypotheses<list_element_finder, arith_literal_table, kernel_t::literal_maker_t,
                                            expr_pool>::list_extremum_fold_hypotheses;
    };
    struct product_folds_t : list_product_fold_hypotheses<list_element_finder, arith_literal_table,
                                                          kernel_t::renderer_t, kernel_t::literal_maker_t, expr_pool> {
        using list_product_fold_hypotheses<list_element_finder, arith_literal_table, kernel_t::renderer_t,
                                           kernel_t::literal_maker_t, expr_pool>::list_product_fold_hypotheses;
    };
    struct count_folds_t : list_count_fold_hypotheses<list_element_finder, arith_literal_table, kernel_t::renderer_t,
                                                      kernel_t::literal_maker_t, expr_pool> {
        using list_count_fold_hypotheses<list_element_finder, arith_literal_table, kernel_t::renderer_t,
                                         kernel_t::literal_maker_t, expr_pool>::list_count_fold_hypotheses;
    };
    struct filterings_t : list_filter_hypotheses<list_element_finder, arith_literal_table, kernel_t::literal_maker_t,
                                                 expr_pool, conditions_union_t> {
        using list_filter_hypotheses<list_element_finder, arith_literal_table, kernel_t::literal_maker_t, expr_pool,
                                     conditions_union_t>::list_filter_hypotheses;
    };
    using map_filters_base_t =
        list_map_filter_hypotheses<list_element_finder, arith_literal_table, fit_t::converter_t,
                                   fit_t::hypotheses_t, conditions_union_t, kernel_t::literal_maker_t, expr_pool>;
    struct map_filters_t : map_filters_base_t {
        using map_filters_base_t::map_filters_base_t;
    };
    using selection_folds_base_t =
        list_selection_fold_hypotheses<list_element_finder, arith_literal_table, fit_t::converter_t,
                                       fit_t::hypotheses_t, kernel_t::literal_maker_t, expr_pool>;
    struct selection_folds_t : selection_folds_base_t {
        using selection_folds_base_t::selection_folds_base_t;
    };
    using factor_folds_base_t =
        list_factor_fold_hypotheses<list_element_finder, arith_literal_table, list_factor_fold_solver,
                                    list_factor_fold_evaluator, fit_t::converter_t, fit_t::hypotheses_t,
                                    kernel_t::literal_maker_t, expr_pool>;
    struct factor_folds_t : factor_folds_base_t {
        using factor_folds_base_t::factor_folds_base_t;
    };
    using sum_folds_base_t =
        list_sum_fold_hypotheses<list_element_finder, arith_literal_table, list_sum_fold_solver,
                                 list_sum_fold_evaluator, fit_t::converter_t, element_union_t,
                                 kernel_t::literal_maker_t, expr_pool>;
    struct sum_folds_t : sum_folds_base_t {
        using sum_folds_base_t::sum_folds_base_t;
    };
    struct listed_folds_t : list_listed_fold_hypotheses<list_element_finder, expr_pool> {
        using list_listed_fold_hypotheses<list_element_finder, expr_pool>::list_listed_fold_hypotheses;
    };
    struct reversals_t : list_reverse_hypotheses<list_element_finder, expr_pool> {
        using list_reverse_hypotheses<list_element_finder, expr_pool>::list_reverse_hypotheses;
    };
    using hypotheses_base_t = pw_combined_proposer<
        constants_t,
        integer_maps_t,
        integer_folds_t,
        filterings_t,
        maps_t,
        folds_t,
        affine_folds_t,
        extremum_folds_t,
        product_folds_t,
        count_folds_t,
        map_filters_t,
        selection_folds_t,
        factor_folds_t,
        sum_folds_t,
        listed_folds_t,
        reversals_t>;
    struct hypotheses_t : hypotheses_base_t {
        using hypotheses_base_t::hypotheses_base_t;
    };

    // ---- rules: add a rule's type here, then to `local_rules_t` (every position) or `root_rules_t` (the root) ----
    struct piecewise_t : pw_fit_rules_manifest<hypotheses_t, pw_evaluator_t, function_maker_t, arith_literal_table,
                                               kernel_t::literal_maker_t> {
        using pw_fit_rules_manifest<hypotheses_t, pw_evaluator_t, function_maker_t,
                                    arith_literal_table, kernel_t::literal_maker_t>::pw_fit_rules_manifest;
    };
    // the laws of list programs: fusion of maps and of filters, the identity map, reverses cancelling
    struct map_fuser_t : list_map_fuser<substituter_t, expr_cost_measurer, expr_pool> {
        using list_map_fuser<substituter_t, expr_cost_measurer, expr_pool>::list_map_fuser;
    };
    struct filter_fuser_t : list_filter_fuser<expr_pool> {
        using list_filter_fuser<expr_pool>::list_filter_fuser;
    };
    struct reverse_canceller_t : list_reverse_canceller<expr_pool> {
        using list_reverse_canceller<expr_pool>::list_reverse_canceller;
    };
    // the polynomial hole binder, at every subterm holding every occurrence of its holes (a map's body)
    struct holes_t : hole_scope_detector<poly_rules_manifest::holes_t, expr_pool> {
        using hole_scope_detector<poly_rules_manifest::holes_t, expr_pool>::hole_scope_detector;
    };
    struct fold_laws_t : list_fold_law_rewriter<expr_pool> {
        using list_fold_law_rewriter<expr_pool>::list_fold_law_rewriter;
    };
    struct fold_map_fuser_t : list_fold_map_fuser<shifter_t, substituter_t, expr_cost_measurer, expr_pool> {
        using list_fold_map_fuser<shifter_t, substituter_t, expr_cost_measurer, expr_pool>::list_fold_map_fuser;
    };
    // holes where a list goes bound to nil, at every subterm holding all of their occurrences
    struct nil_binder_t : list_nil_binder<expr_pool> {
        using list_nil_binder<expr_pool>::list_nil_binder;
    };
    struct nil_scopes_t : hole_scope_detector<nil_binder_t, expr_pool> {
        using hole_scope_detector<nil_binder_t, expr_pool>::hole_scope_detector;
    };
    // a fragment that recurs around different arguments, named once as a helper (`let` and `app`)
    using helpers_base_t = abs_helper_abstractor<shifter_t, abs_index_table, index_maker_t, bound_counter_t, expr_pool,
                                                 expr_pool, expr_cost_measurer>;
    struct helpers_t : helpers_base_t {
        using helpers_base_t::helpers_base_t;
    };

    // ---- the rule lists ----
    using local_rules_base_t = combined_detector<
        piecewise_t::binder_t,
        piecewise_t::absorber_t,
        poly_rules_manifest::local_rules_t,
        map_fuser_t,
        list_identity_map_remover,
        filter_fuser_t,
        reverse_canceller_t,
        fold_laws_t,
        fold_map_fuser_t,
        helpers_t>;
    struct local_rules_t : local_rules_base_t {
        using local_rules_base_t::local_rules_base_t;
    };
    using root_rules_base_t = combined_detector<
        holes_t,
        nil_scopes_t>;
    struct root_rules_t : root_rules_base_t {
        using root_rules_base_t::root_rules_base_t;
    };
    struct subterms_t : subterm_detector<local_rules_t, expr_pool> {
        using subterm_detector<local_rules_t, expr_pool>::subterm_detector;
    };
    struct rules_t : combined_detector<subterms_t, root_rules_t> {
        using combined_detector<subterms_t, root_rules_t>::combined_detector;
    };

    list_fit_rules_manifest(kernel_t& kernel,
                            const std::vector<list_sample>& samples,
                            const poly_fit_limits& fit_limits);

    poly_rules_manifest poly_rules_;
    pw_symbols pw_symbols_;
    abs_symbols abs_symbols_;
    list_symbols list_symbols_;
    num_symbols num_symbols_;
    logic_symbols logic_symbols_;
    uint32_t point_symbol_;
    uint32_t less_symbol_;
    fit_t element_fit_;
    fit_t step_fit_;
    list_element_finder element_finder_;
    list_maker_t list_maker_;
    binder_counter_t binder_counter_;
    body_finder_t body_finder_;
    function_maker_t function_maker_;
    num_prime_store prime_store_;
    sieve_extender_t sieve_extender_;
    nth_prime_finder_t nth_prime_finder_;
    primality_finder_t primality_finder_;
    logic_connective_evaluator connective_evaluator_;
    numbers_t numbers_;
    number_conditions_t number_conditions_;
    conditions_t conditions_;
    element_values_t element_values_;
    step_numbers_t step_numbers_;
    step_number_conditions_t step_number_conditions_;
    step_conditions_t step_conditions_;
    step_values_t step_values_;
    evaluator_t evaluator_;
    list_conditions_t list_conditions_;
    applying_t applying_;
    plain_evaluator_t plain_evaluator_;
    pw_evaluator_t pw_evaluator_;  // reduces with `reducer_`, constructed last
    converter_t converter_;
    constants_t constants_;
    primes_t primes_;
    atoms_t atoms_;
    logic_fit_hypotheses_manifest condition_logic_;
    combinations_t combinations_;
    conditions_union_t conditions_union_;
    assembler_t assembler_;
    guarded_t guarded_;
    integer_maps_t integer_maps_;
    integer_folds_t integer_folds_;
    filterings_t filterings_;
    maps_t maps_;
    folds_t folds_;
    list_affine_fold_solver affine_solver_;
    list_affine_fold_accumulator affine_accumulator_;
    affine_folds_t affine_folds_;
    extremum_folds_t extremum_folds_;
    product_folds_t product_folds_;
    count_folds_t count_folds_;
    map_filters_t map_filters_;
    selection_folds_t selection_folds_;
    list_factor_fold_solver factor_solver_;
    list_factor_fold_evaluator factor_evaluator_;
    factor_folds_t factor_folds_;
    list_sum_fold_solver sum_solver_;
    list_sum_fold_evaluator sum_evaluator_;
    sum_folds_t sum_folds_;
    listed_folds_t listed_folds_;
    reversals_t reversals_;
    hypotheses_t hypotheses_;
    // rules
    piecewise_t piecewise_;
    // constructed last: the index table interns `#2` and above, and interning order is behavior
    abs_index_table index_table_;
    index_maker_t index_maker_;
    bound_counter_t bound_counter_;
    shifter_t shifter_;
    substituter_t substituter_;
    reducer_t reducer_;
    map_fuser_t map_fuser_;
    list_identity_map_remover identity_maps_;
    filter_fuser_t filter_fuser_;
    reverse_canceller_t reverse_canceller_;
    holes_t holes_;
    fold_laws_t fold_laws_;
    fold_map_fuser_t fold_map_fuser_;
    nil_binder_t nil_binder_;
    nil_scopes_t nil_scopes_;
    helpers_t helpers_;

    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
    const expr* initial_;
private:
    static std::vector<uint32_t> intern_placeholders(kernel_t& kernel);
};

#endif
