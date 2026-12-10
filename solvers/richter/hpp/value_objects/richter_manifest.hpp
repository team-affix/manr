#ifndef RICHTER_MANIFEST_HPP
#define RICHTER_MANIFEST_HPP

#include <any>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <typeindex>
#include <vector>
#include "infrastructure/boolean_and_callable.hpp"
#include "infrastructure/boolean_comparer.hpp"
#include "infrastructure/boolean_if_callable.hpp"
#include "infrastructure/boolean_not_callable.hpp"
#include "infrastructure/boolean_or_callable.hpp"
#include "infrastructure/boolean_printer.hpp"
#include "infrastructure/boolean_xor_callable.hpp"
#include "infrastructure/caching_collector.hpp"
#include "infrastructure/default_caching_enumerator.hpp"
#include "rules/default_case_rewriter.hpp"
#include "infrastructure/rewrite_collector.hpp"
#include "rules/boolean_case_rewriter.hpp"
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_collector.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/candidate_table.hpp"
#include "infrastructure/default_case_maker.hpp"
#include "infrastructure/cut_finder.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/equality_table.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/example_deduplicator.hpp"
#include "infrastructure/example_fitter.hpp"
#include "infrastructure/expression_finder.hpp"
#include "infrastructure/format_table.hpp"
#include "infrastructure/function_applier.hpp"
#include "infrastructure/gain_finder.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/integer_add_callable.hpp"
#include "infrastructure/integer_max_callable.hpp"
#include "infrastructure/integer_min_callable.hpp"
#include "infrastructure/integer_comparer.hpp"
#include "infrastructure/integer_equal_callable.hpp"
#include "infrastructure/integer_less_callable.hpp"
#include "infrastructure/integer_linear_solver.hpp"
#include "infrastructure/integer_multiply_callable.hpp"
#include "infrastructure/integer_negate_callable.hpp"
#include "infrastructure/integer_modulo_callable.hpp"
#include "infrastructure/integer_divide_callable.hpp"
#include "infrastructure/integer_pair_callable.hpp"
#include "infrastructure/integer_first_callable.hpp"
#include "infrastructure/integer_second_callable.hpp"
#include "infrastructure/integer_pair_comparer.hpp"
#include "infrastructure/integer_pair_printer.hpp"
#include "infrastructure/loop_until_callable.hpp"
#include "infrastructure/loop_iterate_callable.hpp"
#include "infrastructure/reference_body_measurer.hpp"
#include "infrastructure/integer_printer.hpp"
#include "infrastructure/integer_split_finder.hpp"
#include "infrastructure/integer_subtract_callable.hpp"
#include "infrastructure/integer_sum_writer.hpp"
#include "infrastructure/list_comparer.hpp"
#include "infrastructure/default_function_enumerator.hpp"
#include "infrastructure/list_append_callable.hpp"
#include "infrastructure/list_cons_callable.hpp"
#include "infrastructure/list_drop_callable.hpp"
#include "infrastructure/list_filter_callable.hpp"
#include "infrastructure/list_head_callable.hpp"
#include "infrastructure/list_last_callable.hpp"
#include "infrastructure/list_maximum_callable.hpp"
#include "infrastructure/list_minimum_callable.hpp"
#include "infrastructure/list_sort_callable.hpp"
#include "infrastructure/list_tail_callable.hpp"
#include "infrastructure/list_take_callable.hpp"
#include "infrastructure/list_zip_with_callable.hpp"
#include "infrastructure/list_fold_callable.hpp"
#include "infrastructure/list_length_callable.hpp"
#include "infrastructure/list_map_callable.hpp"
#include "infrastructure/list_printer.hpp"
#include "infrastructure/tree_comparer.hpp"
#include "infrastructure/tree_fold_callable.hpp"
#include "infrastructure/tree_splitter.hpp"
#include "infrastructure/default_definition_unwrapper.hpp"
#include "infrastructure/list_foldr_callable.hpp"
#include "infrastructure/list_splitter.hpp"
#include "infrastructure/loop_recur_callable.hpp"
#include "infrastructure/loop_splitter.hpp"
#include "infrastructure/integer_digit_splitter.hpp"
#include "infrastructure/integer_digits_callable.hpp"
#include "infrastructure/tree_left_callable.hpp"
#include "infrastructure/tree_node_callable.hpp"
#include "infrastructure/tree_printer.hpp"
#include "infrastructure/tree_right_callable.hpp"
#include "infrastructure/tree_value_callable.hpp"
#include "infrastructure/list_reverse_callable.hpp"
#include "infrastructure/default_literal_maker.hpp"
#include "infrastructure/model_printer.hpp"
#include "infrastructure/model_solver.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/reducer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/size_counter.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/step_finder.hpp"
#include "infrastructure/syntax_inliner.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/default_term_bank_table.hpp"
#include "infrastructure/default_term_enumerator.hpp"
#include "infrastructure/term_reader.hpp"
#include "infrastructure/default_term_inliner.hpp"
#include "infrastructure/default_partial_maker.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/text_comparer.hpp"
#include "infrastructure/text_concat_callable.hpp"
#include "infrastructure/text_length_callable.hpp"
#include "infrastructure/text_printer.hpp"
#include "infrastructure/text_reverse_callable.hpp"
#include "infrastructure/text_upper_callable.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/type_finder.hpp"
#include "infrastructure/type_pool.hpp"
#include "infrastructure/type_registrar.hpp"
#include "infrastructure/value_comparer.hpp"
#include "infrastructure/value_printer.hpp"
#include "synthesizers/default_constant_synthesizer.hpp"
#include "synthesizers/default_enumerating_synthesizer.hpp"
#include "synthesizers/integer_affine_synthesizer.hpp"
#include "synthesizers/integer_combination_synthesizer.hpp"
#include "synthesizers/integer_multivariate_synthesizer.hpp"
#include "synthesizers/integer_polynomial_synthesizer.hpp"
#include "synthesizers/default_inverse_synthesizer.hpp"
#include "synthesizers/list_fold_synthesizer.hpp"
#include "synthesizers/list_map_synthesizer.hpp"
#include "synthesizers/list_enumerated_sum_synthesizer.hpp"
#include "synthesizers/list_zip_synthesizer.hpp"
#include "synthesizers/list_sum_synthesizer.hpp"
#include "synthesizers/default_lookup_synthesizer.hpp"
#include "synthesizers/default_piecewise_synthesizer.hpp"
#include "synthesizers/default_projection_synthesizer.hpp"
#include "synthesizers/default_decomposing_synthesizer.hpp"
#include "synthesizers/recursion_synthesizer.hpp"
#include "synthesizers/recursion_history_synthesizer.hpp"
#include "synthesizers/recursion_pair_synthesizer.hpp"
#include "synthesizers/recursion_loop_synthesizer.hpp"
#include "synthesizers/list_filter_synthesizer.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/integer_tree.hpp"
#include "value_objects/integer_pair.hpp"
#include "value_objects/type.hpp"

// The largest body of a function passed as a value (to map, fold, zip_with, filter), and how many of each type.
inline constexpr size_t k_richter_function_body_size = 4;
inline constexpr size_t k_richter_functions_per_type = 25;
// The largest list term a sum is taken over.
inline constexpr size_t k_richter_summed_source_size = 7;

// The largest element function banked, and the most terms: one integer input, so a larger bank is cheap.
inline constexpr size_t k_richter_element_term_size = 9;
inline constexpr size_t k_richter_element_terms = 20000;

// Decomposition's budget: the functions applied to an intermediate's values (their largest body, the most terms
// enumerated for them, and the most of each type), the largest intermediates and the most tried, and the largest
// function applied first when two are chained.
inline constexpr size_t k_richter_decomposed_term_size = 5;
inline constexpr size_t k_richter_decomposed_terms = 1000;
inline constexpr size_t k_richter_intermediate_size = 5;
inline constexpr size_t k_richter_intermediates = 1000;
inline constexpr size_t k_richter_chained_intermediates = 20;
inline constexpr size_t k_richter_chained_size = 4;
inline constexpr size_t k_richter_decomposition_functions = 300;

// The complete layer's budget: the largest model the exhaustive search by size tries at the root, and the most terms
// it keeps. Every model up to that size whose distinct values fit in the bank is found; a larger budget finds more.
inline constexpr size_t k_richter_searched_term_size = 10;
inline constexpr size_t k_richter_searched_terms = 100000;

// The program search's budget: loops over a pair of integers, every computation inside a loop function. The largest
// loop function body and the largest program (counting its loop functions' bodies), unless the caller says otherwise:
// enough for Euclid's algorithm in seconds; a larger budget finds longer programs, at a cost that grows fast. Then the
// most terms enumerated for loop bodies, the most loop functions of each type, the most terms kept, and the steps one
// row may take.
inline constexpr size_t k_richter_default_loop_body_size = 8;
inline constexpr size_t k_richter_default_program_size = 19;
inline constexpr size_t k_richter_loop_body_terms = 200000;
inline constexpr size_t k_richter_loop_functions = 100000;
inline constexpr size_t k_richter_program_terms = 100000;
inline constexpr size_t k_richter_program_steps = 400;

// The largest term enumerated as a part of a while loop's step, in the core's loop synthesizer, and as a part of a
// pair, in its pair synthesizer.
inline constexpr size_t k_richter_loop_part_size = 3;
inline constexpr size_t k_richter_part_term_size = 5;

// The Richter solver over the integer, boolean, list and text domains: the core's cut replacement, starting from the
// lookup piecewise, with every domain's primitives and synthesizers. The stopper is the search strategy: the first
// gaining step or the best one. The collector chooser picks the candidates: every synthesizer, or the core's alone.
// Constituents are declared in dependency order.
template<typename IStopSearch, typename IChooseCollector>
struct richter_manifest {
    using definition_t = std::shared_ptr<const function_definition>;
    struct type_registrar_t : type_registrar<type_pool, equality_table, format_table> {
        using type_registrar<type_pool, equality_table, format_table>::type_registrar;
    };
    struct value_comparer_t : value_comparer<equality_table> {
        using value_comparer<equality_table>::value_comparer;
    };
    struct value_printer_t : value_printer<format_table> {
        using value_printer<format_table>::value_printer;
    };
    struct definition_maker_t : definition_maker<tracing_evaluator, type_finder, type_pool> {
        using definition_maker<tracing_evaluator, type_finder, type_pool>::definition_maker;
    };
    struct example_fitter_t : example_fitter<value_comparer_t> {
        using example_fitter<value_comparer_t>::example_fitter;
    };
    struct model_tracer_t : model_tracer<example_fitter_t, trace, trace> {
        using model_tracer<example_fitter_t, trace, trace>::model_tracer;
    };
    struct slack_finder_t : slack_finder<trace, step_counter> {
        using slack_finder<trace, step_counter>::slack_finder;
    };
    struct signature_finder_t : signature_finder<type_finder> {
        using signature_finder<type_finder>::signature_finder;
    };
    struct row_reader_t : row_reader<step_counter> {
        using row_reader<step_counter>::row_reader;
    };
    struct cut_reader_t : cut_reader<region_finder, signature_finder_t, trace, evaluation_finder, row_reader_t> {
        using cut_reader<region_finder, signature_finder_t, trace, evaluation_finder, row_reader_t>::cut_reader;
    };
    struct candidate_fitter_t
        : candidate_fitter<cycle_detector, slack_finder_t, example_fitter_t, evaluation_finder, row_reader_t> {
        using candidate_fitter<cycle_detector, slack_finder_t, example_fitter_t, evaluation_finder,
                               row_reader_t>::candidate_fitter;
    };
    struct syntax_replacer_t : syntax_replacer<id_maker, node_replacer> {
        using syntax_replacer<id_maker, node_replacer>::syntax_replacer;
    };
    struct cut_replacer_t : cut_replacer<syntax_replacer_t, record_replacer> {
        using cut_replacer<syntax_replacer_t, record_replacer>::cut_replacer;
    };
    struct syntax_inliner_t : syntax_inliner<id_maker, node_replacer> {
        using syntax_inliner<id_maker, node_replacer>::syntax_inliner;
    };
    struct call_inliner_t : call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner> {
        using call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner>::call_inliner;
    };
    struct size_counter_t : size_counter<expression_finder> {
        using size_counter<expression_finder>::size_counter;
    };
    struct cut_finder_t : cut_finder<expression_finder> {
        using cut_finder<expression_finder>::cut_finder;
    };
    struct gain_finder_t : gain_finder<expression_finder> {
        using gain_finder<expression_finder>::gain_finder;
    };
    struct example_deduplicator_t : example_deduplicator<value_printer_t> {
        using example_deduplicator<value_printer_t>::example_deduplicator;
    };
    struct term_writer_t : term_writer<id_maker> {
        using term_writer<id_maker>::term_writer;
    };
    struct literal_maker_t : default_literal_maker<value_printer_t, type_pool, primitive_maker> {
        using default_literal_maker<value_printer_t, type_pool, primitive_maker>::default_literal_maker;
    };
    struct partial_maker_t : default_partial_maker<type_pool, primitive_maker> {
        using default_partial_maker<type_pool, primitive_maker>::default_partial_maker;
    };
    struct term_inliner_t : default_term_inliner<term_reader> {
        using default_term_inliner<term_reader>::default_term_inliner;
    };
    struct case_maker_t : default_case_maker<value_comparer_t, function_applier, type_pool, primitive_maker> {
        using default_case_maker<value_comparer_t, function_applier, type_pool, primitive_maker>::default_case_maker;
    };
    struct constant_synthesizer_t
        : default_constant_synthesizer<value_comparer_t, literal_maker_t, term_writer_t, definition_maker_t> {
        using default_constant_synthesizer<value_comparer_t, literal_maker_t, term_writer_t,
                                   definition_maker_t>::default_constant_synthesizer;
    };
    struct projection_synthesizer_t
        : default_projection_synthesizer<value_comparer_t, term_writer_t, definition_maker_t> {
        using default_projection_synthesizer<value_comparer_t, term_writer_t,
                                             definition_maker_t>::default_projection_synthesizer;
    };
    struct lookup_synthesizer_t : default_lookup_synthesizer<value_printer_t, literal_maker_t, case_maker_t, name_maker,
                                                     term_writer_t, definition_maker_t> {
        using default_lookup_synthesizer<value_printer_t, literal_maker_t, case_maker_t, name_maker, term_writer_t,
                                 definition_maker_t>::default_lookup_synthesizer;
    };
    struct integer_sum_writer_t : integer_sum_writer<literal_maker_t> {
        using integer_sum_writer<literal_maker_t>::integer_sum_writer;
    };
    struct integer_affine_synthesizer_t
        : integer_affine_synthesizer<integer_linear_solver, integer_sum_writer_t, term_writer_t, definition_maker_t> {
        using integer_affine_synthesizer<integer_linear_solver, integer_sum_writer_t, term_writer_t,
                                         definition_maker_t>::integer_affine_synthesizer;
    };
    struct integer_polynomial_synthesizer_t : integer_polynomial_synthesizer<integer_linear_solver,
                                                                             integer_sum_writer_t, term_writer_t,
                                                                             definition_maker_t> {
        using integer_polynomial_synthesizer<integer_linear_solver, integer_sum_writer_t, term_writer_t,
                                             definition_maker_t>::integer_polynomial_synthesizer;
    };
    struct integer_multivariate_synthesizer_t
        : integer_multivariate_synthesizer<integer_linear_solver, integer_sum_writer_t, term_writer_t,
                                           definition_maker_t> {
        using integer_multivariate_synthesizer<integer_linear_solver, integer_sum_writer_t, term_writer_t,
                                               definition_maker_t>::integer_multivariate_synthesizer;
    };
    struct term_enumerator_t : default_term_enumerator<value_printer_t, reference_body_measurer> {
        using default_term_enumerator<value_printer_t, reference_body_measurer>::default_term_enumerator;
    };
    struct function_enumerator_t : default_function_enumerator<term_enumerator_t, term_writer_t, definition_maker_t> {
        using default_function_enumerator<term_enumerator_t, term_writer_t,
                                          definition_maker_t>::default_function_enumerator;
    };
    struct caching_enumerator_t
        : default_caching_enumerator<term_enumerator_t, value_printer_t, default_term_bank_table,
                                     default_term_bank_table> {
        using default_caching_enumerator<term_enumerator_t, value_printer_t, default_term_bank_table,
                                 default_term_bank_table>::default_caching_enumerator;
    };
    struct enumerating_synthesizer_t
        : default_enumerating_synthesizer<caching_enumerator_t, value_comparer_t, term_writer_t, definition_maker_t> {
        using default_enumerating_synthesizer<caching_enumerator_t, value_comparer_t, term_writer_t,
                                      definition_maker_t>::default_enumerating_synthesizer;
    };
    struct integer_combination_synthesizer_t
        : integer_combination_synthesizer<caching_enumerator_t, integer_linear_solver, integer_sum_writer_t,
                                          term_writer_t, definition_maker_t> {
        using integer_combination_synthesizer<caching_enumerator_t, integer_linear_solver, integer_sum_writer_t,
                                              term_writer_t, definition_maker_t>::integer_combination_synthesizer;
    };
    struct integer_split_finder_t : integer_split_finder<literal_maker_t> {
        using integer_split_finder<literal_maker_t>::integer_split_finder;
    };
    struct leaf_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              integer_polynomial_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  integer_polynomial_synthesizer_t>::candidate_collector;
    };
    struct caching_leaf_collector_t
        : caching_collector<leaf_collector_t, value_printer_t, candidate_table, candidate_table> {
        using caching_collector<leaf_collector_t, value_printer_t, candidate_table,
                                candidate_table>::caching_collector;
    };
    struct piecewise_synthesizer_t
        : default_piecewise_synthesizer<caching_enumerator_t, caching_leaf_collector_t, integer_split_finder_t,
                                value_comparer_t, term_reader, term_writer_t, definition_maker_t> {
        using default_piecewise_synthesizer<caching_enumerator_t, caching_leaf_collector_t, integer_split_finder_t,
                                    value_comparer_t, term_reader, term_writer_t,
                                    definition_maker_t>::default_piecewise_synthesizer;
    };
    struct element_collector_t
        : candidate_collector<integer_affine_synthesizer_t, integer_polynomial_synthesizer_t,
                              integer_combination_synthesizer_t, enumerating_synthesizer_t, piecewise_synthesizer_t> {
        using candidate_collector<integer_affine_synthesizer_t, integer_polynomial_synthesizer_t,
                                  integer_combination_synthesizer_t, enumerating_synthesizer_t,
                                  piecewise_synthesizer_t>::candidate_collector;
    };
    struct list_sum_synthesizer_t : list_sum_synthesizer<integer_linear_solver, element_collector_t, literal_maker_t,
                                                         term_writer_t, definition_maker_t> {
        using list_sum_synthesizer<integer_linear_solver, element_collector_t, literal_maker_t, term_writer_t,
                                   definition_maker_t>::list_sum_synthesizer;
    };
    struct list_enumerated_sum_synthesizer_t
        : list_enumerated_sum_synthesizer<caching_enumerator_t, caching_enumerator_t, literal_maker_t, term_writer_t,
                                          definition_maker_t> {
        using list_enumerated_sum_synthesizer<caching_enumerator_t, caching_enumerator_t, literal_maker_t,
                                              term_writer_t, definition_maker_t>::list_enumerated_sum_synthesizer;
    };
    struct list_zip_synthesizer_t
        : list_zip_synthesizer<caching_enumerator_t, caching_enumerator_t, term_writer_t, definition_maker_t> {
        using list_zip_synthesizer<caching_enumerator_t, caching_enumerator_t, term_writer_t,
                                   definition_maker_t>::list_zip_synthesizer;
    };
    struct list_map_synthesizer_t : list_map_synthesizer<element_collector_t, term_writer_t, definition_maker_t> {
        using list_map_synthesizer<element_collector_t, term_writer_t, definition_maker_t>::list_map_synthesizer;
    };
    struct list_fold_synthesizer_t
        : list_fold_synthesizer<caching_enumerator_t, literal_maker_t, term_writer_t, definition_maker_t> {
        using list_fold_synthesizer<caching_enumerator_t, literal_maker_t, term_writer_t,
                                    definition_maker_t>::list_fold_synthesizer;
    };
    struct inner_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              integer_polynomial_synthesizer_t, integer_combination_synthesizer_t,
                              list_map_synthesizer_t, list_fold_synthesizer_t, enumerating_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  integer_polynomial_synthesizer_t, integer_combination_synthesizer_t,
                                  list_map_synthesizer_t, list_fold_synthesizer_t,
                                  enumerating_synthesizer_t>::candidate_collector;
    };
    struct inverse_synthesizer_t
        : default_inverse_synthesizer<inner_collector_t, term_reader, term_writer_t, definition_maker_t> {
        using default_inverse_synthesizer<inner_collector_t, term_reader, term_writer_t,
                                  definition_maker_t>::default_inverse_synthesizer;
    };
    struct candidate_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              integer_polynomial_synthesizer_t, integer_multivariate_synthesizer_t,
                              integer_combination_synthesizer_t, list_map_synthesizer_t, list_fold_synthesizer_t,
                              list_enumerated_sum_synthesizer_t, list_zip_synthesizer_t, list_sum_synthesizer_t,
                              enumerating_synthesizer_t, piecewise_synthesizer_t, inverse_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  integer_polynomial_synthesizer_t, integer_multivariate_synthesizer_t,
                                  integer_combination_synthesizer_t, list_map_synthesizer_t, list_fold_synthesizer_t,
                                  list_enumerated_sum_synthesizer_t, list_zip_synthesizer_t, list_sum_synthesizer_t,
                                  enumerating_synthesizer_t, piecewise_synthesizer_t,
                                  inverse_synthesizer_t>::candidate_collector;
    };
    // The core lifts a list's table to a map or a sum over its elements, whose function is fitted on the elements
    // by the core's own candidates, or else is a lookup on them that the case laws then reduce like any table.
    struct table_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              enumerating_synthesizer_t, lookup_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  enumerating_synthesizer_t, lookup_synthesizer_t>::candidate_collector;
    };
    struct lifted_map_synthesizer_t : list_map_synthesizer<table_collector_t, term_writer_t, definition_maker_t> {
        using list_map_synthesizer<table_collector_t, term_writer_t, definition_maker_t>::list_map_synthesizer;
    };
    struct lifted_sum_synthesizer_t : list_sum_synthesizer<integer_linear_solver, table_collector_t, literal_maker_t,
                                                           term_writer_t, definition_maker_t> {
        using list_sum_synthesizer<integer_linear_solver, table_collector_t, literal_maker_t, term_writer_t,
                                   definition_maker_t>::list_sum_synthesizer;
    };
    struct lifted_collector_t
        : candidate_collector<lifted_map_synthesizer_t, enumerating_synthesizer_t, list_zip_synthesizer_t> {
        using candidate_collector<lifted_map_synthesizer_t, enumerating_synthesizer_t,
                                  list_zip_synthesizer_t>::candidate_collector;
    };
    struct lifted_inverse_synthesizer_t
        : default_inverse_synthesizer<lifted_collector_t, term_reader, term_writer_t, definition_maker_t> {
        using default_inverse_synthesizer<lifted_collector_t, term_reader, term_writer_t,
                                  definition_maker_t>::default_inverse_synthesizer;
    };
    // The core's candidates alone, so that cut replacement does the work: the constant, the projections, affine
    // constants and the small enumerated terms; cuts drawn at a list's elements (a map, a zip or a sum whose function
    // is fitted on the elements); and decomposition through an intermediate value into small steps. No candidate fits
    // a whole composite model.
    // What fits the step above an intermediate value: constants, and the cuts drawn at a list's elements, a filter's
    // test or a map's function, each fitted in turn by the small candidates. Defined below, after the filter.
    struct outer_collector_t;
    struct decomposing_synthesizer_t
        : default_decomposing_synthesizer<caching_enumerator_t, outer_collector_t, value_comparer_t, value_printer_t,
                                  term_writer_t, definition_maker_t> {
        using default_decomposing_synthesizer<caching_enumerator_t, outer_collector_t, value_comparer_t,
                                              value_printer_t,
                                      term_writer_t, definition_maker_t>::default_decomposing_synthesizer;
    };
    // A part of a pair is fitted by the core's smallest candidates.
    struct part_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              enumerating_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  enumerating_synthesizer_t>::candidate_collector;
    };
    struct pair_synthesizer_t
        : recursion_pair_synthesizer<part_collector_t, term_inliner_t, term_writer_t, definition_maker_t> {
        using recursion_pair_synthesizer<part_collector_t, term_inliner_t, term_writer_t,
                                         definition_maker_t>::recursion_pair_synthesizer;
    };
    // A recursion cut's step is fitted by the core's small candidates, decomposition among them; a step over pairs,
    // part by part.
    struct step_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              enumerating_synthesizer_t, decomposing_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  enumerating_synthesizer_t, decomposing_synthesizer_t>::candidate_collector;
    };
    struct pair_step_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, pair_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t,
                                  pair_synthesizer_t>::candidate_collector;
    };
    // The cut drawn at the test of each element of a list.
    struct list_filter_synthesizer_t
        : list_filter_synthesizer<step_collector_t, lookup_synthesizer_t, term_writer_t, definition_maker_t> {
        using list_filter_synthesizer<step_collector_t, lookup_synthesizer_t, term_writer_t,
                                      definition_maker_t>::list_filter_synthesizer;
    };
    struct outer_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              list_filter_synthesizer_t, lifted_map_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  list_filter_synthesizer_t, lifted_map_synthesizer_t>::candidate_collector;
    };
    // The solver of a recursion's step on the rows it is given, defined once the reducer is: a lookup of the rows,
    // reduced by cut replacement.
    struct step_solver_t;
    // The recursion cut over each recursive type: a tree, a list, a count, and a number's binary and decimal digits.
    struct tree_recursion_synthesizer_t
        : recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                tree_splitter, value_printer_t, value_comparer_t,
                                default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                term_writer_t, definition_maker_t> {
        using recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                    tree_splitter, value_printer_t, value_comparer_t,
                                    default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                    term_writer_t, definition_maker_t>::recursion_synthesizer;
    };
    struct list_recursion_synthesizer_t
        : recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                list_splitter, value_printer_t, value_comparer_t,
                                default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                term_writer_t, definition_maker_t> {
        using recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                    list_splitter, value_printer_t, value_comparer_t,
                                    default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                    term_writer_t, definition_maker_t>::recursion_synthesizer;
    };
    struct loop_recursion_synthesizer_t
        : recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                loop_splitter, value_printer_t, value_comparer_t,
                                default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                term_writer_t, definition_maker_t> {
        using recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                    loop_splitter, value_printer_t, value_comparer_t,
                                    default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                    term_writer_t, definition_maker_t>::recursion_synthesizer;
    };
    struct digit_recursion_synthesizer_t
        : recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                integer_digit_splitter, value_printer_t, value_comparer_t,
                                default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                term_writer_t, definition_maker_t> {
        using recursion_synthesizer<step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                    integer_digit_splitter, value_printer_t, value_comparer_t,
                                    default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                    term_writer_t, definition_maker_t>::recursion_synthesizer;
    };
    // The recursion cut into pairs, over a list and a count.
    struct list_pair_recursion_synthesizer_t
        : recursion_synthesizer<pair_step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                list_splitter, value_printer_t, value_comparer_t,
                                default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                term_writer_t, definition_maker_t> {
        using recursion_synthesizer<pair_step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                    list_splitter, value_printer_t, value_comparer_t,
                                    default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                    term_writer_t, definition_maker_t>::recursion_synthesizer;
    };
    struct loop_pair_recursion_synthesizer_t
        : recursion_synthesizer<pair_step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                loop_splitter, value_printer_t, value_comparer_t,
                                default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                term_writer_t, definition_maker_t> {
        using recursion_synthesizer<pair_step_collector_t, lookup_synthesizer_t, step_solver_t, size_counter_t,
                                    loop_splitter, value_printer_t, value_comparer_t,
                                    default_definition_unwrapper, literal_maker_t, partial_maker_t, term_inliner_t,
                                    term_writer_t, definition_maker_t>::recursion_synthesizer;
    };
    // A recurrence on the last two outputs, over a list and a count.
    struct list_history_synthesizer_t
        : recursion_history_synthesizer<list_pair_recursion_synthesizer_t, list_splitter, value_printer_t,
                                        size_counter_t,
                              term_inliner_t, term_writer_t, definition_maker_t> {
        using recursion_history_synthesizer<list_pair_recursion_synthesizer_t, list_splitter, value_printer_t,
                                            size_counter_t,
                                  term_inliner_t, term_writer_t, definition_maker_t>::recursion_history_synthesizer;
    };
    struct loop_history_synthesizer_t
        : recursion_history_synthesizer<loop_pair_recursion_synthesizer_t, loop_splitter, value_printer_t,
                                        size_counter_t,
                              term_inliner_t, term_writer_t, definition_maker_t> {
        using recursion_history_synthesizer<loop_pair_recursion_synthesizer_t, loop_splitter, value_printer_t,
                                            size_counter_t,
                                  term_inliner_t, term_writer_t, definition_maker_t>::recursion_history_synthesizer;
    };
    // A while loop over the pair of two integers, its step's parts enumerated and its test a cut.
    struct loop_synthesizer_t
        : recursion_loop_synthesizer<term_enumerator_t, part_collector_t, value_comparer_t, value_printer_t,
                                     term_inliner_t,
                           term_writer_t, definition_maker_t> {
        using recursion_loop_synthesizer<term_enumerator_t, part_collector_t, value_comparer_t, value_printer_t,
                               term_inliner_t, term_writer_t, definition_maker_t>::recursion_loop_synthesizer;
    };
    struct core_collector_t
        : candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                              enumerating_synthesizer_t, lifted_map_synthesizer_t, list_enumerated_sum_synthesizer_t,
                              list_zip_synthesizer_t, lifted_sum_synthesizer_t, tree_recursion_synthesizer_t,
                              list_recursion_synthesizer_t, loop_recursion_synthesizer_t, list_history_synthesizer_t,
                              loop_history_synthesizer_t, loop_synthesizer_t, list_filter_synthesizer_t,
                              decomposing_synthesizer_t> {
        using candidate_collector<constant_synthesizer_t, projection_synthesizer_t, integer_affine_synthesizer_t,
                                  enumerating_synthesizer_t, lifted_map_synthesizer_t,
                                  list_enumerated_sum_synthesizer_t, list_zip_synthesizer_t, lifted_sum_synthesizer_t,
                                  tree_recursion_synthesizer_t, list_recursion_synthesizer_t,
                                  loop_recursion_synthesizer_t, list_history_synthesizer_t,
                                  loop_history_synthesizer_t, loop_synthesizer_t, list_filter_synthesizer_t,
                                  decomposing_synthesizer_t>::candidate_collector;
    };
    using chosen_collector_t = typename IChooseCollector::template chosen_t<candidate_collector_t, core_collector_t>;
    struct caching_collector_t
        : caching_collector<chosen_collector_t, value_printer_t, candidate_table, candidate_table> {
        using caching_collector<chosen_collector_t, value_printer_t, candidate_table,
                                candidate_table>::caching_collector;
    };
    struct case_rewriter_t
        : default_case_rewriter<caching_enumerator_t, chosen_collector_t, integer_split_finder_t, value_comparer_t,
                        value_printer_t, term_reader, term_writer_t, definition_maker_t, literal_maker_t, case_maker_t,
                        name_maker> {
        using default_case_rewriter<caching_enumerator_t, chosen_collector_t, integer_split_finder_t, value_comparer_t,
                            value_printer_t, term_reader, term_writer_t, definition_maker_t, literal_maker_t,
                            case_maker_t, name_maker>::default_case_rewriter;
    };
    struct boolean_case_rewriter_t : boolean_case_rewriter<term_reader, term_writer_t, definition_maker_t> {
        using boolean_case_rewriter<term_reader, term_writer_t, definition_maker_t>::boolean_case_rewriter;
    };
    struct rewrite_collector_t : rewrite_collector<case_rewriter_t, boolean_case_rewriter_t> {
        using rewrite_collector<case_rewriter_t, boolean_case_rewriter_t>::rewrite_collector;
    };
    struct step_finder_t : step_finder<cut_finder_t, cut_reader_t, example_deduplicator_t, caching_collector_t,
                                       rewrite_collector_t, gain_finder_t, candidate_fitter_t, IStopSearch> {
        using step_finder<cut_finder_t, cut_reader_t, example_deduplicator_t, caching_collector_t,
                          rewrite_collector_t, gain_finder_t, candidate_fitter_t, IStopSearch>::step_finder;
    };
    struct reducer_t : reducer<step_finder_t, cut_replacer_t, call_inliner_t> {
        using reducer<step_finder_t, cut_replacer_t, call_inliner_t>::reducer;
    };
    struct exhaustive_synthesizer_t
        : default_enumerating_synthesizer<term_enumerator_t, value_comparer_t, term_writer_t, definition_maker_t> {
        using default_enumerating_synthesizer<term_enumerator_t, value_comparer_t, term_writer_t,
                                      definition_maker_t>::default_enumerating_synthesizer;
    };
    // The synthesizers the root's data is handed to: the recursions whose steps are inferred when the data shows
    // none, too costly for every cut; exhaustive searches by size that fit the whole model (the complete layer), which
    // the core runs without; last a lookup, which fits any data, reduced only when no smaller model came before it.
    struct searched_start_collector_t
        : candidate_collector<tree_recursion_synthesizer_t, list_recursion_synthesizer_t,
                              loop_recursion_synthesizer_t, digit_recursion_synthesizer_t,
                              digit_recursion_synthesizer_t, exhaustive_synthesizer_t, exhaustive_synthesizer_t,
                              lookup_synthesizer_t> {
        using candidate_collector<tree_recursion_synthesizer_t, list_recursion_synthesizer_t,
                                  loop_recursion_synthesizer_t, digit_recursion_synthesizer_t,
                                  digit_recursion_synthesizer_t, exhaustive_synthesizer_t, exhaustive_synthesizer_t,
                                  lookup_synthesizer_t>::candidate_collector;
    };
    struct unsearched_start_collector_t
        : candidate_collector<tree_recursion_synthesizer_t, list_recursion_synthesizer_t,
                              loop_recursion_synthesizer_t, digit_recursion_synthesizer_t,
                              digit_recursion_synthesizer_t, lookup_synthesizer_t> {
        using candidate_collector<tree_recursion_synthesizer_t, list_recursion_synthesizer_t,
                                  loop_recursion_synthesizer_t, digit_recursion_synthesizer_t,
                                  digit_recursion_synthesizer_t, lookup_synthesizer_t>::candidate_collector;
    };
    using chosen_start_collector_t =
        typename IChooseCollector::template chosen_t<searched_start_collector_t, unsearched_start_collector_t>;
    struct step_start_collector_t : candidate_collector<lookup_synthesizer_t> {
        using candidate_collector<lookup_synthesizer_t>::candidate_collector;
    };
    struct step_solver_t
        : model_solver<example_deduplicator_t, step_start_collector_t, model_tracer_t, reducer_t, size_counter_t> {
        using model_solver<example_deduplicator_t, step_start_collector_t, model_tracer_t, reducer_t,
                           size_counter_t>::model_solver;
    };
    struct model_solver_t
        : model_solver<example_deduplicator_t, chosen_start_collector_t, model_tracer_t, reducer_t, size_counter_t> {
        using model_solver<example_deduplicator_t, chosen_start_collector_t, model_tracer_t, reducer_t,
                           size_counter_t>::model_solver;
    };

    richter_manifest(size_t loop_body_size = k_richter_default_loop_body_size,
                     size_t program_size = k_richter_default_program_size);

    // The core's stores and doers.
    type_pool types_;
    equality_table equalities_;
    format_table formats_;
    type_registrar_t type_registrar_;
    id_maker ids_;
    name_maker names_;
    node_replacer node_replacer_;
    type_finder type_finder_;
    tracing_evaluator evaluator_;
    definition_maker_t definition_maker_;
    primitive_maker primitive_maker_;
    function_applier function_applier_;
    value_comparer_t value_comparer_;
    value_printer_t value_printer_;
    example_fitter_t example_fitter_;
    trace trace_;
    model_tracer_t model_tracer_;
    step_counter step_counter_;
    slack_finder_t slack_finder_;
    evaluation_finder evaluation_finder_;
    cycle_detector cycle_detector_;
    region_finder region_finder_;
    signature_finder_t signature_finder_;
    row_reader_t row_reader_;
    cut_reader_t cut_reader_;
    candidate_fitter_t candidate_fitter_;
    syntax_replacer_t syntax_replacer_;
    record_replacer record_replacer_;
    cut_replacer_t cut_replacer_;
    syntax_inliner_t syntax_inliner_;
    record_inliner record_inliner_;
    call_inliner_t call_inliner_;
    expression_finder expression_finder_;
    size_counter_t size_counter_;
    cut_finder_t cut_finder_;
    gain_finder_t gain_finder_;
    example_deduplicator_t example_deduplicator_;
    term_writer_t term_writer_;
    literal_maker_t literal_maker_;
    case_maker_t case_maker_;
    model_printer model_printer_;

    // The domains' types.
    const type* integer_type_;
    const type* boolean_type_;
    const type* list_type_;
    const type* text_type_;
    const type* integer_unary_type_;
    const type* integer_binary_type_;
    const type* integer_test_type_;
    const type* integer_choice_type_;
    const type* boolean_unary_type_;
    const type* boolean_binary_type_;
    const type* boolean_choice_type_;
    const type* list_choice_type_;
    const type* text_choice_type_;
    const type* list_measure_type_;
    const type* list_unary_type_;
    const type* list_cons_type_;
    const type* list_map_type_;
    const type* list_fold_type_;
    const type* integer_predicate_type_;
    const type* list_binary_type_;
    const type* list_zip_type_;
    const type* list_filter_type_;
    const type* list_test_type_;
    const type* text_unary_type_;
    const type* text_binary_type_;
    const type* text_measure_type_;
    const type* integer_pair_type_;
    const type* integer_pair_make_type_;
    const type* integer_pair_part_type_;
    const type* integer_pair_unary_type_;
    const type* integer_pair_test_type_;
    const type* loop_until_type_;
    const type* loop_iterate_type_;
    const type* tree_type_;
    const type* tree_measure_type_;
    const type* tree_unary_type_;
    const type* tree_node_type_;
    const type* integer_ternary_type_;
    const type* list_step_type_;
    const type* tree_fold_integer_type_;
    const type* tree_fold_tree_type_;
    const type* tree_fold_list_type_;
    const type* boolean_tree_step_type_;
    const type* tree_fold_boolean_type_;
    const type* integer_boolean_step_type_;
    const type* list_foldr_list_type_;
    const type* list_foldr_boolean_type_;
    const type* loop_recur_integer_type_;
    const type* loop_recur_list_type_;
    const type* loop_recur_boolean_type_;
    const type* integer_pair_step_type_;
    const type* list_foldr_pair_type_;
    const type* loop_recur_pair_type_;

    // The integer domain's primitives.
    definition_t integer_zero_;
    definition_t integer_one_;
    definition_t integer_add_;
    definition_t integer_subtract_;
    definition_t integer_multiply_;
    definition_t integer_negate_;
    definition_t integer_max_;
    definition_t integer_min_;
    definition_t integer_less_;
    definition_t integer_equal_;
    definition_t integer_if_;

    // The boolean domain's primitives.
    definition_t boolean_true_;
    definition_t boolean_false_;
    definition_t boolean_and_;
    definition_t boolean_or_;
    definition_t boolean_xor_;
    definition_t boolean_not_;
    definition_t boolean_if_;

    // The list domain's primitives.
    definition_t list_length_;
    definition_t list_reverse_;
    definition_t list_cons_;
    definition_t list_map_;
    definition_t list_fold_;
    definition_t list_if_;
    definition_t list_head_;
    definition_t list_last_;
    definition_t list_maximum_;
    definition_t list_minimum_;
    definition_t list_tail_;
    definition_t list_sort_;
    definition_t list_append_;
    definition_t list_take_;
    definition_t list_drop_;
    definition_t list_zip_with_;
    definition_t list_filter_;

    // The text domain's primitives.
    definition_t text_concat_;
    definition_t text_length_;
    definition_t text_reverse_;
    definition_t text_upper_;
    definition_t text_if_;

    // The integer domain's division and pairs, and the loop domain's primitives.
    definition_t integer_modulo_;
    definition_t integer_divide_;
    definition_t integer_pair_;
    definition_t integer_first_;
    definition_t integer_second_;
    definition_t loop_until_;
    definition_t loop_iterate_;
    // The tree domain's primitives: one fold per result type, all running the one structural recursion.
    definition_t tree_empty_;
    definition_t tree_node_;
    definition_t tree_value_;
    definition_t tree_left_;
    definition_t tree_right_;
    definition_t tree_fold_integer_;
    definition_t tree_fold_tree_;
    definition_t tree_fold_list_;
    definition_t tree_fold_boolean_;
    // Structural recursion over a list (from the right) and over a count, one per result type.
    definition_t list_foldr_integer_;
    definition_t list_foldr_list_;
    definition_t list_foldr_boolean_;
    definition_t loop_recur_integer_;
    definition_t loop_recur_list_;
    definition_t loop_recur_boolean_;
    definition_t list_foldr_pair_;
    definition_t loop_recur_pair_;
    // Recursion over a number's binary and decimal digits, one per result type.
    definition_t binary_fold_integer_;
    definition_t binary_fold_boolean_;
    definition_t decimal_fold_integer_;
    definition_t decimal_fold_boolean_;

    // The synthesizers, and the search.
    constant_synthesizer_t constant_synthesizer_;
    projection_synthesizer_t projection_synthesizer_;
    lookup_synthesizer_t lookup_synthesizer_;
    integer_linear_solver integer_linear_solver_;
    integer_sum_writer_t integer_sum_writer_;
    integer_affine_synthesizer_t integer_affine_synthesizer_;
    integer_polynomial_synthesizer_t integer_polynomial_synthesizer_;
    integer_multivariate_synthesizer_t integer_multivariate_synthesizer_;
    reference_body_measurer reference_body_measurer_;
    term_enumerator_t function_term_enumerator_;
    function_enumerator_t function_enumerator_;
    std::vector<definition_t> functions_;
    term_enumerator_t term_enumerator_;
    default_term_bank_table term_bank_table_;
    caching_enumerator_t caching_enumerator_;
    term_enumerator_t element_enumerator_;
    default_term_bank_table element_bank_table_;
    caching_enumerator_t caching_element_enumerator_;
    term_reader term_reader_;
    enumerating_synthesizer_t enumerating_synthesizer_;
    integer_combination_synthesizer_t integer_combination_synthesizer_;
    integer_split_finder_t integer_split_finder_;
    leaf_collector_t leaf_collector_;
    candidate_table leaf_table_;
    caching_leaf_collector_t caching_leaf_collector_;
    piecewise_synthesizer_t piecewise_synthesizer_;
    element_collector_t element_collector_;
    list_map_synthesizer_t list_map_synthesizer_;
    list_fold_synthesizer_t list_fold_synthesizer_;
    list_enumerated_sum_synthesizer_t list_enumerated_sum_synthesizer_;
    list_zip_synthesizer_t list_zip_synthesizer_;
    list_sum_synthesizer_t list_sum_synthesizer_;
    inner_collector_t inner_collector_;
    inverse_synthesizer_t inverse_synthesizer_;
    candidate_collector_t candidate_collector_;
    table_collector_t table_collector_;
    lifted_map_synthesizer_t lifted_map_synthesizer_;
    lifted_sum_synthesizer_t lifted_sum_synthesizer_;
    lifted_collector_t lifted_collector_;
    lifted_inverse_synthesizer_t lifted_inverse_synthesizer_;
    term_enumerator_t decomposed_enumerator_;
    function_enumerator_t decomposition_function_enumerator_;
    std::vector<definition_t> decomposition_functions_;
    decomposing_synthesizer_t decomposing_synthesizer_;
    partial_maker_t partial_maker_;
    term_inliner_t term_inliner_;
    term_enumerator_t part_enumerator_;
    default_term_bank_table part_bank_table_;
    caching_enumerator_t caching_part_enumerator_;
    enumerating_synthesizer_t part_enumerating_synthesizer_;
    part_collector_t part_collector_;
    pair_synthesizer_t pair_synthesizer_;
    step_collector_t step_collector_;
    pair_step_collector_t pair_step_collector_;
    default_definition_unwrapper definition_unwrapper_;
    tree_splitter tree_splitter_;
    list_splitter list_splitter_;
    loop_splitter loop_splitter_;
    integer_digit_splitter binary_splitter_;
    integer_digit_splitter decimal_splitter_;
    std::map<const type*, std::vector<definition_t>> recursion_combiners_;
    std::map<const type*, std::vector<std::any>> recursion_values_;
    std::set<const type*> recursion_inferred_types_;
    tree_recursion_synthesizer_t tree_recursion_synthesizer_;
    list_recursion_synthesizer_t list_recursion_synthesizer_;
    loop_recursion_synthesizer_t loop_recursion_synthesizer_;
    list_pair_recursion_synthesizer_t list_pair_recursion_synthesizer_;
    loop_pair_recursion_synthesizer_t loop_pair_recursion_synthesizer_;
    // The same recursions inferring a step the data does not show: handed only the root's data, so inferred once.
    tree_recursion_synthesizer_t root_tree_recursion_synthesizer_;
    list_recursion_synthesizer_t root_list_recursion_synthesizer_;
    loop_recursion_synthesizer_t root_loop_recursion_synthesizer_;
    digit_recursion_synthesizer_t root_binary_recursion_synthesizer_;
    digit_recursion_synthesizer_t root_decimal_recursion_synthesizer_;
    list_history_synthesizer_t list_history_synthesizer_;
    loop_history_synthesizer_t loop_history_synthesizer_;
    term_enumerator_t loop_part_enumerator_;
    loop_synthesizer_t loop_synthesizer_;
    list_filter_synthesizer_t list_filter_synthesizer_;
    outer_collector_t outer_collector_;
    core_collector_t core_collector_;
    candidate_table candidate_table_;
    caching_collector_t caching_collector_;
    case_rewriter_t case_rewriter_;
    boolean_case_rewriter_t boolean_case_rewriter_;
    rewrite_collector_t rewrite_collector_;
    IStopSearch stopper_;
    step_finder_t step_finder_;
    reducer_t reducer_;
    term_enumerator_t searched_enumerator_;
    exhaustive_synthesizer_t exhaustive_synthesizer_;
    term_enumerator_t loop_body_enumerator_;
    function_enumerator_t loop_function_enumerator_;
    std::vector<definition_t> loop_functions_;
    term_enumerator_t program_enumerator_;
    exhaustive_synthesizer_t program_synthesizer_;
    step_start_collector_t step_start_collector_;
    step_solver_t step_solver_;
    searched_start_collector_t searched_start_collector_;
    unsearched_start_collector_t unsearched_start_collector_;
    model_solver_t model_solver_;
};

#define RICHTER_MANIFEST_TEMPLATE template<typename IStopSearch, typename IChooseCollector>
#define RICHTER_MANIFEST richter_manifest<IStopSearch, IChooseCollector>

RICHTER_MANIFEST_TEMPLATE
RICHTER_MANIFEST::richter_manifest(size_t loop_body_size, size_t program_size)
    : types_()
    , equalities_()
    , formats_()
    , type_registrar_(types_, equalities_, formats_)
    , ids_()
    , names_()
    , node_replacer_()
    , type_finder_()
    , evaluator_()
    , definition_maker_(evaluator_, type_finder_, types_)
    , primitive_maker_()
    , function_applier_()
    , value_comparer_(equalities_)
    , value_printer_(formats_)
    , example_fitter_(value_comparer_)
    , trace_()
    , model_tracer_(example_fitter_, trace_, trace_)
    , step_counter_()
    , slack_finder_(trace_, step_counter_)
    , evaluation_finder_()
    , cycle_detector_()
    , region_finder_()
    , signature_finder_(type_finder_)
    , row_reader_(step_counter_)
    , cut_reader_(region_finder_, signature_finder_, trace_, evaluation_finder_, row_reader_)
    , candidate_fitter_(cycle_detector_, slack_finder_, example_fitter_, evaluation_finder_, row_reader_)
    , syntax_replacer_(ids_, node_replacer_)
    , record_replacer_()
    , cut_replacer_(syntax_replacer_, record_replacer_)
    , syntax_inliner_(ids_, node_replacer_)
    , record_inliner_()
    , call_inliner_(syntax_inliner_, trace_, evaluation_finder_, record_inliner_)
    , expression_finder_()
    , size_counter_(expression_finder_)
    , cut_finder_(expression_finder_)
    , gain_finder_(expression_finder_)
    , example_deduplicator_(value_printer_)
    , term_writer_(ids_)
    , literal_maker_(value_printer_, types_, primitive_maker_)
    , case_maker_(value_comparer_, function_applier_, types_, primitive_maker_)
    , model_printer_()
    , integer_type_(type_registrar_.register_type(typeid(integer), type_equality{.equals = integer_comparer()},
                                                  type_format{.print = integer_printer()}))
    , boolean_type_(type_registrar_.register_type(typeid(bool), type_equality{.equals = boolean_comparer()},
                                                  type_format{.print = boolean_printer()}))
    , list_type_(type_registrar_.register_type(typeid(integer_list), type_equality{.equals = list_comparer()},
                                               type_format{.print = list_printer()}))
    , text_type_(type_registrar_.register_type(typeid(std::string), type_equality{.equals = text_comparer()},
                                               type_format{.print = text_printer()}))
    , integer_unary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_}, .return_type = integer_type_}}))
    , integer_binary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, integer_type_}, .return_type = integer_type_}}))
    , integer_test_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, integer_type_}, .return_type = boolean_type_}}))
    , integer_choice_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_type_, integer_type_, integer_type_}, .return_type = integer_type_}}))
    , boolean_unary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_type_}, .return_type = boolean_type_}}))
    , boolean_binary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_type_, boolean_type_}, .return_type = boolean_type_}}))
    , boolean_choice_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_type_, boolean_type_, boolean_type_}, .return_type = boolean_type_}}))
    , list_choice_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_type_, list_type_, list_type_}, .return_type = list_type_}}))
    , text_choice_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_type_, text_type_, text_type_}, .return_type = text_type_}}))
    , list_measure_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_type_}, .return_type = integer_type_}}))
    , list_unary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_type_}, .return_type = list_type_}}))
    , list_cons_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, list_type_}, .return_type = list_type_}}))
    , list_map_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_unary_type_, list_type_}, .return_type = list_type_}}))
    , list_fold_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_binary_type_, integer_type_, list_type_}, .return_type = integer_type_}}))
    , integer_predicate_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_}, .return_type = boolean_type_}}))
    , list_binary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_type_, list_type_}, .return_type = list_type_}}))
    , list_zip_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_binary_type_, list_type_, list_type_}, .return_type = list_type_}}))
    , list_filter_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_predicate_type_, list_type_}, .return_type = list_type_}}))
    , list_test_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_type_}, .return_type = boolean_type_}}))
    , text_unary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {text_type_}, .return_type = text_type_}}))
    , text_binary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {text_type_, text_type_}, .return_type = text_type_}}))
    , text_measure_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {text_type_}, .return_type = integer_type_}}))
    , integer_pair_type_(type_registrar_.register_type(typeid(integer_pair),
                                                       type_equality{.equals = integer_pair_comparer()},
                                                       type_format{.print = integer_pair_printer()}))
    , integer_pair_make_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, integer_type_}, .return_type = integer_pair_type_}}))
    , integer_pair_part_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_pair_type_}, .return_type = integer_type_}}))
    , integer_pair_unary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_pair_type_}, .return_type = integer_pair_type_}}))
    , integer_pair_test_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_pair_type_}, .return_type = boolean_type_}}))
    , loop_until_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_pair_test_type_, integer_pair_unary_type_, integer_pair_type_},
          .return_type = integer_pair_type_}}))
    , loop_iterate_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, integer_pair_unary_type_, integer_pair_type_},
          .return_type = integer_pair_type_}}))
    , tree_type_(type_registrar_.register_type(typeid(integer_tree), type_equality{.equals = tree_comparer()},
                                               type_format{.print = tree_printer()}))
    , tree_measure_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {tree_type_}, .return_type = integer_type_}}))
    , tree_unary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {tree_type_}, .return_type = tree_type_}}))
    , tree_node_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, tree_type_, tree_type_}, .return_type = tree_type_}}))
    , integer_ternary_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, integer_type_, integer_type_}, .return_type = integer_type_}}))
    , list_step_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, list_type_, list_type_}, .return_type = list_type_}}))
    , tree_fold_integer_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_ternary_type_, integer_type_, tree_type_}, .return_type = integer_type_}}))
    , tree_fold_tree_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {tree_node_type_, tree_type_, tree_type_}, .return_type = tree_type_}}))
    , tree_fold_list_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_step_type_, list_type_, tree_type_}, .return_type = list_type_}}))
    , boolean_tree_step_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, boolean_type_, boolean_type_}, .return_type = boolean_type_}}))
    , tree_fold_boolean_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {boolean_tree_step_type_, boolean_type_, tree_type_}, .return_type = boolean_type_}}))
    , integer_boolean_step_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, boolean_type_}, .return_type = boolean_type_}}))
    , list_foldr_list_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_cons_type_, list_type_, list_type_}, .return_type = list_type_}}))
    , list_foldr_boolean_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_boolean_step_type_, boolean_type_, list_type_}, .return_type = boolean_type_}}))
    , loop_recur_integer_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_binary_type_, integer_type_, integer_type_}, .return_type = integer_type_}}))
    , loop_recur_list_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {list_cons_type_, list_type_, integer_type_}, .return_type = list_type_}}))
    , loop_recur_boolean_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_boolean_step_type_, boolean_type_, integer_type_},
          .return_type = boolean_type_}}))
    , integer_pair_step_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_type_, integer_pair_type_}, .return_type = integer_pair_type_}}))
    , list_foldr_pair_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_pair_step_type_, integer_pair_type_, list_type_},
          .return_type = integer_pair_type_}}))
    , loop_recur_pair_type_(types_.intern(type{.content = function_signature{
          .parameter_types = {integer_pair_step_type_, integer_pair_type_, integer_type_},
          .return_type = integer_pair_type_}}))
    , integer_zero_(literal_maker_.make_literal(integer_type_, std::any(integer(0))))
    , integer_one_(literal_maker_.make_literal(integer_type_, std::any(integer(1))))
    , integer_add_(primitive_maker_.make_primitive("add", integer_binary_type_, integer_add_callable()))
    , integer_subtract_(primitive_maker_.make_primitive("subtract", integer_binary_type_,
                                                        integer_subtract_callable()))
    , integer_multiply_(primitive_maker_.make_primitive("multiply", integer_binary_type_,
                                                        integer_multiply_callable()))
    , integer_negate_(primitive_maker_.make_primitive("negate", integer_unary_type_, integer_negate_callable()))
    , integer_max_(primitive_maker_.make_primitive("max", integer_binary_type_, integer_max_callable()))
    , integer_min_(primitive_maker_.make_primitive("min", integer_binary_type_, integer_min_callable()))
    , integer_less_(primitive_maker_.make_primitive("less", integer_test_type_, integer_less_callable()))
    , integer_equal_(primitive_maker_.make_primitive("equal", integer_test_type_, integer_equal_callable()))
    , integer_if_(primitive_maker_.make_primitive("if", integer_choice_type_, boolean_if_callable()))
    , boolean_true_(literal_maker_.make_literal(boolean_type_, std::any(true)))
    , boolean_false_(literal_maker_.make_literal(boolean_type_, std::any(false)))
    , boolean_and_(primitive_maker_.make_primitive("and", boolean_binary_type_, boolean_and_callable()))
    , boolean_or_(primitive_maker_.make_primitive("or", boolean_binary_type_, boolean_or_callable()))
    , boolean_xor_(primitive_maker_.make_primitive("xor", boolean_binary_type_, boolean_xor_callable()))
    , boolean_not_(primitive_maker_.make_primitive("not", boolean_unary_type_, boolean_not_callable()))
    , boolean_if_(primitive_maker_.make_primitive("if", boolean_choice_type_, boolean_if_callable()))
    , list_length_(primitive_maker_.make_primitive("length", list_measure_type_, list_length_callable()))
    , list_reverse_(primitive_maker_.make_primitive("reverse", list_unary_type_, list_reverse_callable()))
    , list_cons_(primitive_maker_.make_primitive("cons", list_cons_type_, list_cons_callable()))
    , list_map_(primitive_maker_.make_primitive("map", list_map_type_,
                                                list_map_callable<function_applier>(function_applier_)))
    , list_fold_(primitive_maker_.make_primitive("fold", list_fold_type_,
                                                 list_fold_callable<function_applier>(function_applier_)))
    , list_if_(primitive_maker_.make_primitive("if", list_choice_type_, boolean_if_callable()))
    , list_head_(primitive_maker_.make_primitive("head", list_measure_type_, list_head_callable()))
    , list_last_(primitive_maker_.make_primitive("last", list_measure_type_, list_last_callable()))
    , list_maximum_(primitive_maker_.make_primitive("maximum", list_measure_type_, list_maximum_callable()))
    , list_minimum_(primitive_maker_.make_primitive("minimum", list_measure_type_, list_minimum_callable()))
    , list_tail_(primitive_maker_.make_primitive("tail", list_unary_type_, list_tail_callable()))
    , list_sort_(primitive_maker_.make_primitive("sort", list_unary_type_, list_sort_callable()))
    , list_append_(primitive_maker_.make_primitive("append", list_binary_type_, list_append_callable()))
    , list_take_(primitive_maker_.make_primitive("take", list_cons_type_, list_take_callable()))
    , list_drop_(primitive_maker_.make_primitive("drop", list_cons_type_, list_drop_callable()))
    , list_zip_with_(primitive_maker_.make_primitive("zip_with", list_zip_type_,
                                                     list_zip_with_callable<function_applier>(function_applier_)))
    , list_filter_(primitive_maker_.make_primitive("filter", list_filter_type_,
                                                   list_filter_callable<function_applier>(function_applier_)))
    , text_concat_(primitive_maker_.make_primitive("concat", text_binary_type_, text_concat_callable()))
    , text_length_(primitive_maker_.make_primitive("text_length", text_measure_type_, text_length_callable()))
    , text_reverse_(primitive_maker_.make_primitive("text_reverse", text_unary_type_, text_reverse_callable()))
    , text_upper_(primitive_maker_.make_primitive("upper", text_unary_type_, text_upper_callable()))
    , text_if_(primitive_maker_.make_primitive("if", text_choice_type_, boolean_if_callable()))
    , integer_modulo_(primitive_maker_.make_primitive("mod", integer_binary_type_, integer_modulo_callable()))
    , integer_divide_(primitive_maker_.make_primitive("div", integer_binary_type_, integer_divide_callable()))
    , integer_pair_(primitive_maker_.make_primitive("pair", integer_pair_make_type_, integer_pair_callable()))
    , integer_first_(primitive_maker_.make_primitive("first", integer_pair_part_type_, integer_first_callable()))
    , integer_second_(primitive_maker_.make_primitive("second", integer_pair_part_type_, integer_second_callable()))
    , loop_until_(primitive_maker_.make_primitive("until", loop_until_type_,
                                                  loop_until_callable<function_applier>(function_applier_)))
    , loop_iterate_(primitive_maker_.make_primitive("iterate", loop_iterate_type_,
                                                    loop_iterate_callable<function_applier>(function_applier_)))
    , tree_empty_(literal_maker_.make_literal(tree_type_, std::any(integer_tree{.node = nullptr})))
    , tree_node_(primitive_maker_.make_primitive("node", tree_node_type_, tree_node_callable()))
    , tree_value_(primitive_maker_.make_primitive("value", tree_measure_type_, tree_value_callable()))
    , tree_left_(primitive_maker_.make_primitive("left", tree_unary_type_, tree_left_callable()))
    , tree_right_(primitive_maker_.make_primitive("right", tree_unary_type_, tree_right_callable()))
    , tree_fold_integer_(primitive_maker_.make_primitive("fold", tree_fold_integer_type_,
                                                         tree_fold_callable<function_applier>(function_applier_)))
    , tree_fold_tree_(primitive_maker_.make_primitive("fold", tree_fold_tree_type_,
                                                      tree_fold_callable<function_applier>(function_applier_)))
    , tree_fold_list_(primitive_maker_.make_primitive("fold", tree_fold_list_type_,
                                                      tree_fold_callable<function_applier>(function_applier_)))
    , tree_fold_boolean_(primitive_maker_.make_primitive("fold", tree_fold_boolean_type_,
                                                         tree_fold_callable<function_applier>(function_applier_)))
    , list_foldr_integer_(primitive_maker_.make_primitive("foldr", list_fold_type_,
                                                          list_foldr_callable<function_applier>(function_applier_)))
    , list_foldr_list_(primitive_maker_.make_primitive("foldr", list_foldr_list_type_,
                                                       list_foldr_callable<function_applier>(function_applier_)))
    , list_foldr_boolean_(primitive_maker_.make_primitive("foldr", list_foldr_boolean_type_,
                                                          list_foldr_callable<function_applier>(function_applier_)))
    , loop_recur_integer_(primitive_maker_.make_primitive("recur", loop_recur_integer_type_,
                                                          loop_recur_callable<function_applier>(function_applier_)))
    , loop_recur_list_(primitive_maker_.make_primitive("recur", loop_recur_list_type_,
                                                       loop_recur_callable<function_applier>(function_applier_)))
    , loop_recur_boolean_(primitive_maker_.make_primitive("recur", loop_recur_boolean_type_,
                                                          loop_recur_callable<function_applier>(function_applier_)))
    , list_foldr_pair_(primitive_maker_.make_primitive("foldr", list_foldr_pair_type_,
                                                       list_foldr_callable<function_applier>(function_applier_)))
    , loop_recur_pair_(primitive_maker_.make_primitive("recur", loop_recur_pair_type_,
                                                       loop_recur_callable<function_applier>(function_applier_)))
    , binary_fold_integer_(primitive_maker_.make_primitive(
          "fold_bits", loop_recur_integer_type_,
          integer_digits_callable<function_applier>(function_applier_, integer(2))))
    , binary_fold_boolean_(primitive_maker_.make_primitive(
          "fold_bits", loop_recur_boolean_type_,
          integer_digits_callable<function_applier>(function_applier_, integer(2))))
    , decimal_fold_integer_(primitive_maker_.make_primitive(
          "fold_digits", loop_recur_integer_type_,
          integer_digits_callable<function_applier>(function_applier_, integer(10))))
    , decimal_fold_boolean_(primitive_maker_.make_primitive(
          "fold_digits", loop_recur_boolean_type_,
          integer_digits_callable<function_applier>(function_applier_, integer(10))))
    , constant_synthesizer_(value_comparer_, literal_maker_, term_writer_, definition_maker_)
    , projection_synthesizer_(value_comparer_, term_writer_, definition_maker_)
    , lookup_synthesizer_(value_printer_, literal_maker_, case_maker_, names_, term_writer_, definition_maker_)
    , integer_linear_solver_()
    , integer_sum_writer_(literal_maker_, integer_type_, integer_add_, integer_subtract_, integer_multiply_)
    , integer_affine_synthesizer_(integer_linear_solver_, integer_sum_writer_, term_writer_, definition_maker_,
                                  integer_type_)
    , integer_polynomial_synthesizer_(integer_linear_solver_, integer_sum_writer_, term_writer_, definition_maker_,
                                      integer_type_, integer_multiply_)
    , integer_multivariate_synthesizer_(integer_linear_solver_, integer_sum_writer_, term_writer_, definition_maker_,
                                        integer_type_, integer_multiply_)
    , reference_body_measurer_()
    , function_term_enumerator_(value_printer_, reference_body_measurer_,
                                std::vector<definition_t>{integer_zero_, integer_one_, integer_add_,
                                                          integer_subtract_, integer_multiply_, integer_negate_,
                                                          integer_less_, integer_equal_, integer_if_, boolean_and_,
                                                          boolean_or_, boolean_not_},
                                std::vector<definition_t>{}, k_richter_function_body_size, k_default_default_max_terms,
                                k_default_default_steps_per_call)
    , function_enumerator_(function_term_enumerator_, term_writer_, definition_maker_,
                           std::map<const type*, std::vector<std::any>>{
                               {integer_type_, {std::any(integer(-2)), std::any(integer(-1)), std::any(integer(0)),
                                                std::any(integer(1)), std::any(integer(2)), std::any(integer(3)),
                                                std::any(integer(5))}},
                               {boolean_type_, {std::any(true), std::any(false)}}},
                           std::vector<definition_t>{integer_add_, integer_subtract_, integer_multiply_,
                                                     integer_negate_},
                           k_richter_functions_per_type)
    , functions_(function_enumerator_.enumerate_functions(
          {integer_unary_type_, integer_binary_type_, integer_predicate_type_}))
    , term_enumerator_(value_printer_, reference_body_measurer_,
                       std::vector<definition_t>{integer_zero_, integer_one_, boolean_true_, boolean_false_,
                                                 integer_add_, integer_subtract_, integer_multiply_, integer_negate_,
                                                 integer_max_, integer_min_, integer_modulo_, integer_divide_,
                                                 integer_less_, integer_equal_, integer_if_, boolean_and_, boolean_or_,
                                                 boolean_xor_, boolean_not_, list_length_, list_reverse_, list_cons_,
                                                 text_concat_, text_length_, text_reverse_, text_upper_, list_map_,
                                                 list_fold_, list_head_, list_last_, list_maximum_, list_minimum_,
                                                 list_tail_, list_sort_, list_append_, list_take_, list_drop_,
                                                 list_zip_with_, list_filter_, tree_empty_, tree_node_, tree_value_,
                                                 tree_left_, tree_right_},
                       functions_)
    , term_bank_table_()
    , caching_enumerator_(term_enumerator_, value_printer_, term_bank_table_, term_bank_table_)
    , element_enumerator_(value_printer_, reference_body_measurer_,
                          std::vector<definition_t>{integer_zero_, integer_one_, boolean_true_, boolean_false_,
                                                    integer_add_, integer_subtract_, integer_multiply_,
                                                    integer_negate_, integer_less_, integer_equal_, integer_if_,
                                                    boolean_and_, boolean_or_, boolean_not_},
                          std::vector<definition_t>{}, k_richter_element_term_size, k_richter_element_terms,
                          k_default_default_steps_per_call)
    , element_bank_table_()
    , caching_element_enumerator_(element_enumerator_, value_printer_, element_bank_table_, element_bank_table_)
    , term_reader_()
    , enumerating_synthesizer_(caching_enumerator_, value_comparer_, term_writer_, definition_maker_)
    , integer_combination_synthesizer_(caching_enumerator_, integer_linear_solver_, integer_sum_writer_,
                                       term_writer_, definition_maker_, integer_type_)
    , integer_split_finder_(literal_maker_, integer_type_, integer_less_)
    , leaf_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                      integer_polynomial_synthesizer_)
    , leaf_table_()
    , caching_leaf_collector_(leaf_collector_, value_printer_, leaf_table_, leaf_table_)
    , piecewise_synthesizer_(caching_enumerator_, caching_leaf_collector_, integer_split_finder_, value_comparer_,
                             term_reader_, term_writer_, definition_maker_, boolean_type_, std::any(true),
                             std::vector<definition_t>{integer_if_, boolean_if_, list_if_, text_if_})
    , element_collector_(integer_affine_synthesizer_, integer_polynomial_synthesizer_,
                         integer_combination_synthesizer_, enumerating_synthesizer_, piecewise_synthesizer_)
    , list_map_synthesizer_(element_collector_, term_writer_, definition_maker_, integer_type_, list_type_, list_map_)
    , list_fold_synthesizer_(caching_enumerator_, literal_maker_, term_writer_, definition_maker_, integer_type_,
                             list_type_, list_fold_, std::vector<definition_t>{integer_add_, integer_multiply_},
                             std::vector<integer>{integer(0), integer(1)})
    , list_enumerated_sum_synthesizer_(caching_enumerator_, caching_element_enumerator_, literal_maker_, term_writer_,
                                       definition_maker_, integer_type_, list_type_, integer_add_, list_map_,
                                       list_fold_, k_richter_summed_source_size)
    , list_zip_synthesizer_(caching_enumerator_, caching_element_enumerator_, term_writer_, definition_maker_,
                            integer_type_, list_type_, list_zip_with_)
    , list_sum_synthesizer_(integer_linear_solver_, element_collector_, literal_maker_, term_writer_, definition_maker_,
                            integer_type_, list_type_, integer_add_, list_map_, list_fold_)
    , inner_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                       integer_polynomial_synthesizer_, integer_combination_synthesizer_, list_map_synthesizer_,
                       list_fold_synthesizer_, enumerating_synthesizer_)
    , inverse_synthesizer_(inner_collector_, term_reader_, term_writer_, definition_maker_,
                           std::vector<typename inverse_synthesizer_t::pair_t>{{list_reverse_, list_reverse_},
                                                                      {integer_negate_, integer_negate_},
                                                                      {text_reverse_, text_reverse_}})
    , candidate_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                           integer_polynomial_synthesizer_, integer_multivariate_synthesizer_,
                           integer_combination_synthesizer_, list_map_synthesizer_, list_fold_synthesizer_,
                           list_enumerated_sum_synthesizer_, list_zip_synthesizer_, list_sum_synthesizer_,
                           enumerating_synthesizer_, piecewise_synthesizer_, inverse_synthesizer_)
    , table_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                       enumerating_synthesizer_, lookup_synthesizer_)
    , lifted_map_synthesizer_(table_collector_, term_writer_, definition_maker_, integer_type_, list_type_, list_map_)
    , lifted_sum_synthesizer_(integer_linear_solver_, table_collector_, literal_maker_, term_writer_, definition_maker_,
                              integer_type_, list_type_, integer_add_, list_map_, list_fold_)
    , lifted_collector_(lifted_map_synthesizer_, enumerating_synthesizer_, list_zip_synthesizer_)
    , lifted_inverse_synthesizer_(lifted_collector_, term_reader_, term_writer_, definition_maker_,
                                  std::vector<typename lifted_inverse_synthesizer_t::pair_t>{
                                      {list_reverse_, list_reverse_}})
    , decomposed_enumerator_(value_printer_, reference_body_measurer_,
                             std::vector<definition_t>{integer_zero_, integer_one_, boolean_true_, boolean_false_,
                                                       integer_add_, integer_subtract_, integer_multiply_,
                                                       integer_negate_, integer_less_, integer_equal_, integer_if_,
                                                       boolean_and_, boolean_or_, boolean_xor_, boolean_not_,
                                                       list_length_, list_reverse_, list_cons_, text_concat_,
                                                       text_length_, text_reverse_, text_upper_, list_map_, list_fold_,
                                                       list_head_, list_last_, list_maximum_, list_minimum_,
                                                       list_tail_, list_sort_, list_append_, list_take_, list_drop_,
                                                       list_zip_with_, list_filter_},
                             functions_, k_richter_decomposed_term_size, k_richter_decomposed_terms,
                             k_default_default_steps_per_call)
    , decomposition_function_enumerator_(
          decomposed_enumerator_, term_writer_, definition_maker_,
          std::map<const type*, std::vector<std::any>>{
              {integer_type_, {std::any(integer(-2)), std::any(integer(-1)), std::any(integer(0)),
                               std::any(integer(1)), std::any(integer(2)), std::any(integer(3)),
                               std::any(integer(5))}},
              {boolean_type_, {std::any(true), std::any(false)}},
              {list_type_, {std::any(integer_list{}), std::any(integer_list{integer(3)}),
                            std::any(integer_list{integer(1), integer(2)}),
                            std::any(integer_list{integer(-2), integer(5), integer(0)}),
                            std::any(integer_list{integer(4), integer(4), integer(1), integer(7)}),
                            std::any(integer_list{integer(9), integer(-3), integer(2), integer(6), integer(-1)})}},
              {text_type_, {std::any(std::string()), std::any(std::string("a")), std::any(std::string("ab")),
                            std::any(std::string("Hey"))}}},
          std::vector<definition_t>{}, k_richter_decomposition_functions)
    , decomposition_functions_(decomposition_function_enumerator_.enumerate_functions(
          {integer_unary_type_, integer_predicate_type_, boolean_unary_type_, list_measure_type_, list_unary_type_,
           list_test_type_, text_unary_type_, text_measure_type_}))
    , decomposing_synthesizer_(caching_enumerator_, outer_collector_, value_comparer_, value_printer_,
                               term_writer_, definition_maker_, decomposition_functions_,
                               k_richter_intermediate_size, k_richter_intermediates, k_richter_chained_intermediates,
                               k_richter_chained_size)
    , partial_maker_(types_, primitive_maker_)
    , term_inliner_(term_reader_)
    , part_enumerator_(value_printer_, reference_body_measurer_,
                       std::vector<definition_t>{integer_zero_, integer_one_, boolean_true_, boolean_false_,
                                                 integer_add_, integer_subtract_, integer_multiply_, integer_negate_,
                                                 integer_max_, integer_min_, integer_modulo_, integer_divide_,
                                                 integer_less_, integer_equal_, integer_if_, boolean_and_, boolean_or_,
                                                 boolean_xor_, boolean_not_},
                       std::vector<definition_t>{}, k_richter_part_term_size, k_default_default_max_terms,
                       k_default_default_steps_per_call)
    , part_bank_table_()
    , caching_part_enumerator_(part_enumerator_, value_printer_, part_bank_table_, part_bank_table_)
    , part_enumerating_synthesizer_(caching_part_enumerator_, value_comparer_, term_writer_, definition_maker_)
    , part_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                      part_enumerating_synthesizer_)
    , pair_synthesizer_(part_collector_, term_inliner_, term_writer_, definition_maker_, integer_pair_type_,
                        integer_type_, integer_pair_, integer_first_, integer_second_)
    , step_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                      enumerating_synthesizer_, decomposing_synthesizer_)
    , pair_step_collector_(constant_synthesizer_, projection_synthesizer_, pair_synthesizer_)
    , definition_unwrapper_()
    , tree_splitter_()
    , list_splitter_()
    , loop_splitter_()
    , binary_splitter_(integer(2))
    , decimal_splitter_(integer(10))
    , recursion_combiners_{{integer_type_, {integer_add_, integer_max_, integer_min_, integer_multiply_}},
                           {boolean_type_, {boolean_or_, boolean_and_}}}
    , recursion_values_{{boolean_type_, {std::any(false), std::any(true)}}}
    , recursion_inferred_types_{integer_type_, boolean_type_}
    , tree_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, tree_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        tree_type_,
        std::vector<const type*>{integer_type_}, 2,
        std::map<const type*, definition_t>{
            {integer_type_, tree_fold_integer_},
            {tree_type_, tree_fold_tree_},
            {list_type_, tree_fold_list_},
            {boolean_type_, tree_fold_boolean_}},
        std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
        std::set<const type*>{}, k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments, 0,
        k_core_default_budget)
    , list_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, list_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        list_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_type_, list_foldr_integer_},
            {list_type_, list_foldr_list_},
            {boolean_type_, list_foldr_boolean_}},
        std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
        std::set<const type*>{}, k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments, 0,
        k_core_default_budget)
    , loop_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, loop_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        integer_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_type_, loop_recur_integer_},
            {list_type_, loop_recur_list_},
            {boolean_type_, loop_recur_boolean_}},
        std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
        std::set<const type*>{}, k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments, 0,
        k_core_default_budget)
    , list_pair_recursion_synthesizer_(
        pair_step_collector_, lookup_synthesizer_, step_solver_, size_counter_, list_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        list_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_pair_type_, list_foldr_pair_}},
        std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
        std::set<const type*>{}, k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments, 0,
        k_core_default_budget)
    , loop_pair_recursion_synthesizer_(
        pair_step_collector_, lookup_synthesizer_, step_solver_, size_counter_, loop_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        integer_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_pair_type_, loop_recur_pair_}},
        std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
        std::set<const type*>{}, k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments, 0,
        k_core_default_budget)
    , root_tree_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, tree_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        tree_type_,
        std::vector<const type*>{integer_type_}, 2,
        std::map<const type*, definition_t>{
            {integer_type_, tree_fold_integer_},
            {tree_type_, tree_fold_tree_},
            {list_type_, tree_fold_list_},
            {boolean_type_, tree_fold_boolean_}},
        recursion_combiners_, recursion_values_, recursion_inferred_types_,
        k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments,
        k_recursion_default_max_inferred_depth, k_core_default_budget)
    , root_list_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, list_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        list_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_type_, list_foldr_integer_},
            {list_type_, list_foldr_list_},
            {boolean_type_, list_foldr_boolean_}},
        recursion_combiners_, recursion_values_, recursion_inferred_types_,
        k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments,
        k_recursion_default_max_inferred_depth, k_core_default_budget)
    , root_loop_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, loop_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        integer_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_type_, loop_recur_integer_},
            {list_type_, loop_recur_list_},
            {boolean_type_, loop_recur_boolean_}},
        recursion_combiners_, recursion_values_, recursion_inferred_types_,
        k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments,
        k_recursion_default_max_inferred_depth, k_core_default_budget)
    , root_binary_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, binary_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        integer_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_type_, binary_fold_integer_},
            {boolean_type_, binary_fold_boolean_}},
        recursion_combiners_, recursion_values_, recursion_inferred_types_,
        k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments,
        k_recursion_default_max_inferred_depth, k_core_default_budget)
    , root_decimal_recursion_synthesizer_(
        step_collector_, lookup_synthesizer_, step_solver_, size_counter_, decimal_splitter_,
        value_printer_, value_comparer_, definition_unwrapper_, literal_maker_, partial_maker_, term_inliner_,
        term_writer_, definition_maker_,
        integer_type_,
        std::vector<const type*>{integer_type_}, 1,
        std::map<const type*, definition_t>{
            {integer_type_, decimal_fold_integer_},
            {boolean_type_, decimal_fold_boolean_}},
        recursion_combiners_, recursion_values_, recursion_inferred_types_,
        k_recursion_default_steps_per_step, k_recursion_default_max_keyed_arguments,
        k_recursion_default_max_inferred_depth, k_core_default_budget)
    , list_history_synthesizer_(list_pair_recursion_synthesizer_, list_splitter_, value_printer_, size_counter_,
                                term_inliner_, term_writer_, definition_maker_, list_type_, integer_type_,
                                integer_pair_type_, integer_pair_, integer_first_)
    , loop_history_synthesizer_(loop_pair_recursion_synthesizer_, loop_splitter_, value_printer_, size_counter_,
                                term_inliner_, term_writer_, definition_maker_, integer_type_, integer_type_,
                                integer_pair_type_, integer_pair_, integer_first_)
    , loop_part_enumerator_(value_printer_, reference_body_measurer_,
                            std::vector<definition_t>{integer_zero_, integer_one_, integer_add_, integer_subtract_,
                                                      integer_multiply_, integer_modulo_, integer_divide_,
                                                      integer_max_, integer_min_},
                            std::vector<definition_t>{}, k_richter_loop_part_size, k_default_default_max_terms,
                            k_default_default_steps_per_call)
    , loop_synthesizer_(loop_part_enumerator_, part_collector_, value_comparer_, value_printer_, term_inliner_,
                        term_writer_, definition_maker_, integer_type_, integer_pair_type_, boolean_type_,
                        integer_pair_, integer_first_, integer_second_, loop_until_)
    , list_filter_synthesizer_(step_collector_, lookup_synthesizer_, term_writer_, definition_maker_, integer_type_,
                               boolean_type_, list_type_, list_filter_)
    , outer_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                       list_filter_synthesizer_, lifted_map_synthesizer_)
    , core_collector_(constant_synthesizer_, projection_synthesizer_, integer_affine_synthesizer_,
                      enumerating_synthesizer_, lifted_map_synthesizer_, list_enumerated_sum_synthesizer_,
                      list_zip_synthesizer_, lifted_sum_synthesizer_, tree_recursion_synthesizer_,
                      list_recursion_synthesizer_, loop_recursion_synthesizer_, list_history_synthesizer_,
                      loop_history_synthesizer_, loop_synthesizer_, list_filter_synthesizer_,
                      decomposing_synthesizer_)
    , candidate_table_()
    , caching_collector_(IChooseCollector::choose_collector(candidate_collector_, core_collector_), value_printer_,
                         candidate_table_, candidate_table_)
    , case_rewriter_(caching_enumerator_, IChooseCollector::choose_collector(candidate_collector_, core_collector_),
                     integer_split_finder_, value_comparer_, value_printer_, term_reader_, term_writer_,
                     definition_maker_, literal_maker_, case_maker_, names_)
    , boolean_case_rewriter_(term_reader_, term_writer_, definition_maker_, boolean_type_,
                             std::vector<definition_t>{integer_if_, boolean_if_, list_if_, text_if_},
                             std::vector<definition_t>{integer_equal_})
    , rewrite_collector_(case_rewriter_, boolean_case_rewriter_)
    , stopper_()
    , step_finder_(cut_finder_, cut_reader_, example_deduplicator_, caching_collector_, rewrite_collector_,
                   gain_finder_, candidate_fitter_, stopper_)
    , reducer_(step_finder_, cut_replacer_, call_inliner_)
    , searched_enumerator_(value_printer_, reference_body_measurer_,
                           std::vector<definition_t>{integer_zero_, integer_one_, boolean_true_, boolean_false_,
                                                     integer_add_, integer_subtract_, integer_multiply_,
                                                     integer_negate_, integer_less_, integer_equal_, integer_if_,
                                                     boolean_and_, boolean_or_, boolean_xor_, boolean_not_,
                                                     list_length_, list_reverse_, list_cons_, text_concat_,
                                                     text_length_, text_reverse_, text_upper_, list_map_, list_fold_,
                                                     list_head_, list_last_, list_maximum_, list_minimum_,
                                                     list_tail_, list_sort_, list_append_, list_take_, list_drop_,
                                                     list_zip_with_, list_filter_},
                           functions_, k_richter_searched_term_size, k_richter_searched_terms,
                           k_default_default_steps_per_call)
    , exhaustive_synthesizer_(searched_enumerator_, value_comparer_, term_writer_, definition_maker_)
    , loop_body_enumerator_(value_printer_, reference_body_measurer_,
                            std::vector<definition_t>{integer_zero_, integer_one_, integer_add_, integer_subtract_,
                                                      integer_multiply_, integer_modulo_, integer_divide_,
                                                      integer_less_, integer_equal_, integer_pair_, integer_first_,
                                                      integer_second_},
                            std::vector<definition_t>{}, loop_body_size, k_richter_loop_body_terms,
                            k_default_default_steps_per_call)
    , loop_function_enumerator_(loop_body_enumerator_, term_writer_, definition_maker_,
                                std::map<const type*, std::vector<std::any>>{
                                    {integer_pair_type_, {
                                    std::any(integer_pair{.first = integer(0), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(0), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(1), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(2), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(3), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(4), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(7), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(12), .second = integer(-3)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(0)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(1)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(2)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(3)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(4)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(7)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(12)}),
                                    std::any(integer_pair{.first = integer(-3), .second = integer(-3)})}}},
                                std::vector<definition_t>{}, k_richter_loop_functions)
    , loop_functions_(
          loop_function_enumerator_.enumerate_functions({integer_pair_test_type_, integer_pair_unary_type_}))
    , program_enumerator_(value_printer_, reference_body_measurer_,
                          std::vector<definition_t>{integer_zero_, integer_one_, integer_pair_, integer_first_,
                                                    integer_second_, loop_until_, loop_iterate_},
                          loop_functions_, program_size, k_richter_program_terms, k_richter_program_steps)
    , program_synthesizer_(program_enumerator_, value_comparer_, term_writer_, definition_maker_)
    , step_start_collector_(lookup_synthesizer_)
    , step_solver_(example_deduplicator_, step_start_collector_, model_tracer_, reducer_, size_counter_)
    , searched_start_collector_(root_tree_recursion_synthesizer_, root_list_recursion_synthesizer_,
                                root_loop_recursion_synthesizer_, root_binary_recursion_synthesizer_,
                                root_decimal_recursion_synthesizer_, exhaustive_synthesizer_, program_synthesizer_,
                                lookup_synthesizer_)
    , unsearched_start_collector_(root_tree_recursion_synthesizer_, root_list_recursion_synthesizer_,
                                  root_loop_recursion_synthesizer_, root_binary_recursion_synthesizer_,
                                  root_decimal_recursion_synthesizer_, lookup_synthesizer_)
    , model_solver_(example_deduplicator_,
                    IChooseCollector::choose_collector(searched_start_collector_, unsearched_start_collector_),
                    model_tracer_, reducer_, size_counter_) {}

#undef RICHTER_MANIFEST_TEMPLATE
#undef RICHTER_MANIFEST

#endif
