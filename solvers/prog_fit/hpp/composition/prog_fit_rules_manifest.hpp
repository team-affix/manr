#ifndef PROG_FIT_RULES_MANIFEST_HPP
#define PROG_FIT_RULES_MANIFEST_HPP

#include <cstdint>
#include <vector>
#include "composition/poly_kernel_manifest.hpp"
#include "composition/poly_rules_manifest.hpp"
#include "composition/pw_fit_rules_manifest.hpp"
#include "hypotheses/prog_decomposing_hypotheses.hpp"
#include "hypotheses/prog_enumerative_hypotheses.hpp"
#include "hypotheses/pw_constant_hypotheses.hpp"
#include "infrastructure/abs_binder_counter.hpp"
#include "infrastructure/abs_bound_counter.hpp"
#include "infrastructure/abs_function_maker.hpp"
#include "infrastructure/abs_index_maker.hpp"
#include "infrastructure/abs_index_shifter.hpp"
#include "infrastructure/abs_index_table.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/hole_finder.hpp"
#include "infrastructure/list_element_finder.hpp"
#include "infrastructure/list_maker.hpp"
#include "infrastructure/abs_reducer.hpp"
#include "infrastructure/abs_substituter.hpp"
#include "infrastructure/prog_condition_evaluator.hpp"
#include "infrastructure/prog_enumerator.hpp"
#include "infrastructure/prog_evaluator.hpp"
#include "infrastructure/prog_hole_filler.hpp"
#include "infrastructure/prog_interpreter.hpp"
#include "infrastructure/prog_lambda_maker.hpp"
#include "infrastructure/prog_program_finder.hpp"
#include "infrastructure/prog_relation_matcher.hpp"
#include "infrastructure/prog_spec_builder.hpp"
#include "infrastructure/prog_value_parser.hpp"
#include "infrastructure/combined_detector.hpp"
#include "infrastructure/pw_evaluator.hpp"
#include "infrastructure/pw_combined_proposer.hpp"
#include "infrastructure/subterm_detector.hpp"
#include "infrastructure/symbol_table.hpp"
#include "rules/abs_helper_abstractor.hpp"
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/list_symbols.hpp"
#include "value_objects/prog_sample.hpp"
#include "value_objects/prog_symbols.hpp"
#include "value_objects/pw_symbols.hpp"

// The rules for fitting generic programs to data of any shape (integers, lists, nested lists, trees, records, tuples
// of inputs), on a polynomial kernel: the samples, parsed from text (`prog_value_parser`), become a piecewise with an
// open catch-all; the piecewise rules bind it to constants and to programs of many steps found by the decomposer
// (`prog_decomposing_hypotheses`: each step read off the outputs, the rest solved recursively, helpers used twice),
// each step the smallest the enumerator finds (`prog_enumerator`, through `prog_program_finder` and
// `prog_hole_filler`; `prog_enumerative_hypotheses` proposes its program for a whole data set), evaluated by the
// program interpreter; the polynomial rules compress bodies, and a fragment that recurs around
// different arguments is named once as a helper (`abs_helper_abstractor`).
struct prog_fit_rules_manifest {
    using kernel_t = poly_kernel_manifest;
    // ---- support: what the hypotheses and rules use ----
    struct index_maker_t : abs_index_maker<symbol_table, expr_pool, abs_index_table, abs_index_table, abs_index_table> {
        using abs_index_maker<symbol_table, expr_pool, abs_index_table, abs_index_table,
                              abs_index_table>::abs_index_maker;
    };
    struct list_maker_t : list_maker<expr_pool> {
        using list_maker<expr_pool>::list_maker;
    };
    struct lambda_maker_t : prog_lambda_maker<kernel_t::literal_maker_t, expr_pool> {
        using prog_lambda_maker<kernel_t::literal_maker_t, expr_pool>::prog_lambda_maker;
    };
    using interpreter_base_t = prog_interpreter<abs_index_table, arith_literal_table, kernel_t::literal_maker_t,
                                                expr_pool, list_element_finder, list_maker_t, hole_finder>;
    struct interpreter_t : interpreter_base_t {
        using interpreter_base_t::interpreter_base_t;
    };
    struct evaluator_t : prog_evaluator<interpreter_t> {
        using prog_evaluator<interpreter_t>::prog_evaluator;
    };
    struct condition_evaluator_t : prog_condition_evaluator<interpreter_t, arith_literal_table> {
        using prog_condition_evaluator<interpreter_t, arith_literal_table>::prog_condition_evaluator;
    };
    struct pw_evaluator_t : pw_evaluator<evaluator_t, condition_evaluator_t> {
        using pw_evaluator<evaluator_t, condition_evaluator_t>::pw_evaluator;
    };
    struct function_maker_t : abs_function_maker<kernel_t::literal_maker_t, expr_pool> {
        using abs_function_maker<kernel_t::literal_maker_t, expr_pool>::abs_function_maker;
    };
    struct parser_t : prog_value_parser<kernel_t::literal_maker_t, expr_pool, symbol_table, expr_pool, list_maker_t> {
        using prog_value_parser<kernel_t::literal_maker_t, expr_pool, symbol_table, expr_pool,
                                list_maker_t>::prog_value_parser;
    };
    struct matcher_t : prog_relation_matcher<arith_literal_table, list_element_finder> {
        using prog_relation_matcher<arith_literal_table, list_element_finder>::prog_relation_matcher;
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
    struct spec_builder_t : prog_spec_builder<hole_finder> {
        using prog_spec_builder<hole_finder>::prog_spec_builder;
    };
    using enumerator_base_t = prog_enumerator<interpreter_t, matcher_t, arith_literal_table, kernel_t::literal_maker_t,
                                              index_maker_t, expr_pool, list_element_finder, lambda_maker_t,
                                              expr_cost_measurer>;
    struct enumerator_t : enumerator_base_t {
        using enumerator_base_t::enumerator_base_t;
    };
    struct program_finder_t : prog_program_finder<enumerator_t> {
        using prog_program_finder<enumerator_t>::prog_program_finder;
    };
    struct hole_filler_t : prog_hole_filler<enumerator_t> {
        using prog_hole_filler<enumerator_t>::prog_hole_filler;
    };
    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    struct constants_t : pw_constant_hypotheses<expr_cost_measurer> {
        using pw_constant_hypotheses<expr_cost_measurer>::pw_constant_hypotheses;
    };
    struct programs_t : prog_enumerative_hypotheses<spec_builder_t, program_finder_t> {
        using prog_enumerative_hypotheses<spec_builder_t, program_finder_t>::prog_enumerative_hypotheses;
    };
    using compositions_base_t = prog_decomposing_hypotheses<program_finder_t, hole_filler_t, interpreter_t, matcher_t,
                                                            arith_literal_table, kernel_t::literal_maker_t,
                                                            index_maker_t, expr_pool, expr_pool, list_element_finder,
                                                            list_maker_t, lambda_maker_t, expr_cost_measurer,
                                                            spec_builder_t>;
    struct compositions_t : compositions_base_t {
        using compositions_base_t::compositions_base_t;
    };
    using hypotheses_base_t = pw_combined_proposer<
        constants_t,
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
        helpers_t>;
    struct local_rules_t : local_rules_base_t {
        using local_rules_base_t::local_rules_base_t;
    };
    using root_rules_base_t = combined_detector<>;
    struct root_rules_t : root_rules_base_t {
        using root_rules_base_t::root_rules_base_t;
    };
    struct subterms_t : subterm_detector<local_rules_t, expr_pool> {
        using subterm_detector<local_rules_t, expr_pool>::subterm_detector;
    };
    struct rules_t : combined_detector<subterms_t, root_rules_t> {
        using combined_detector<subterms_t, root_rules_t>::combined_detector;
    };

    prog_fit_rules_manifest(kernel_t& kernel, const std::vector<prog_sample>& samples);

    poly_rules_manifest poly_rules_;
    pw_symbols pw_symbols_;
    abs_symbols abs_symbols_;
    prog_symbols prog_symbols_;
    // support
    abs_index_table index_table_;
    index_maker_t index_maker_;
    list_symbols list_symbols_;
    list_element_finder element_finder_;
    list_maker_t list_maker_;
    lambda_maker_t lambda_maker_;
    interpreter_t interpreter_;
    evaluator_t evaluator_;
    condition_evaluator_t condition_evaluator_;
    pw_evaluator_t pw_evaluator_;
    function_maker_t function_maker_;
    parser_t parser_;
    matcher_t matcher_;
    binder_counter_t binder_counter_;
    bound_counter_t bound_counter_;
    shifter_t shifter_;
    substituter_t substituter_;
    reducer_t reducer_;
    spec_builder_t spec_builder_;
    enumerator_t enumerator_;
    program_finder_t program_finder_;
    hole_filler_t hole_filler_;
    std::vector<pw_data_point> points_;
    // hypotheses
    constants_t constants_;
    programs_t programs_;
    compositions_t compositions_;
    hypotheses_t hypotheses_;
    // rules
    piecewise_t piecewise_;
    helpers_t helpers_;
    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
    const expr* initial_;
private:
    static prog_symbols intern_symbols(kernel_t& kernel);
    static std::vector<pw_data_point> parse_samples(parser_t& parser, const std::vector<prog_sample>& samples);
};

#endif
