#ifndef LOGIC_FIT_HYPOTHESES_MANIFEST_HPP
#define LOGIC_FIT_HYPOTHESES_MANIFEST_HPP

#include <cstddef>
#include <cstdint>
#include <vector>
#include "composition/poly_kernel_manifest.hpp"
#include "hypotheses/logic_bidecomposition_hypotheses.hpp"
#include "hypotheses/logic_cover_hypotheses.hpp"
#include "hypotheses/logic_parity_hypotheses.hpp"
#include "hypotheses/logic_primitive_hypotheses.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/logic_condition_evaluator.hpp"
#include "infrastructure/logic_connective_evaluator.hpp"
#include "infrastructure/logic_cover_finder.hpp"
#include "infrastructure/logic_leaf_condition_evaluator.hpp"
#include "infrastructure/logic_parity_solver.hpp"
#include "infrastructure/logic_point_maker.hpp"
#include "infrastructure/logic_table_finder.hpp"
#include "infrastructure/pw_combined_proposer.hpp"
#include "value_objects/logic_symbols.hpp"

// Boolean function fitting over the given input symbols, as a hypothesis source another domain can own: given truth
// table data (`point(b1, ..., bk) -> b` of 0s and 1s, unseen rows as don't cares), `hypotheses_` proposes parities,
// covers, primitives and compositions of any depth over the inputs. A domain that reduces part of its problem to a
// Boolean function (a condition over its own predicates) owns one, with placeholder inputs it then substitutes.
// Compositions get `max_decompositions`: a domain fitting its conditions passes the small `k_condition_decompositions`
// (conditions are small) and `k_condition_atoms` placeholder inputs, the most atoms a condition combines.
struct logic_fit_hypotheses_manifest {
    using kernel_t = poly_kernel_manifest;
    static constexpr size_t k_condition_atoms = 6;
    static constexpr size_t k_condition_decompositions = 50;

    // ---- support: what the hypotheses use ----
    struct leaf_conditions_t : logic_leaf_condition_evaluator<arith_literal_table> {
        using logic_leaf_condition_evaluator<arith_literal_table>::logic_leaf_condition_evaluator;
    };
    struct conditions_t : logic_condition_evaluator<leaf_conditions_t, logic_connective_evaluator> {
        using logic_condition_evaluator<leaf_conditions_t, logic_connective_evaluator>::logic_condition_evaluator;
    };
    struct point_maker_t : logic_point_maker<kernel_t::literal_maker_t, expr_pool> {
        using logic_point_maker<kernel_t::literal_maker_t, expr_pool>::logic_point_maker;
    };
    struct table_finder_t : logic_table_finder<arith_literal_table> {
        using logic_table_finder<arith_literal_table>::logic_table_finder;
    };

    // ---- hypotheses: add one's type here, then to `hypotheses_t` ----
    struct parities_t : logic_parity_hypotheses<table_finder_t, logic_parity_solver, expr_pool> {
        using logic_parity_hypotheses<table_finder_t, logic_parity_solver, expr_pool>::logic_parity_hypotheses;
    };
    struct covers_t : logic_cover_hypotheses<table_finder_t, logic_cover_finder, expr_pool> {
        using logic_cover_hypotheses<table_finder_t, logic_cover_finder, expr_pool>::logic_cover_hypotheses;
    };
    struct primitives_t : logic_primitive_hypotheses<table_finder_t, logic_connective_evaluator, expr_pool> {
        using logic_primitive_hypotheses<table_finder_t, logic_connective_evaluator, expr_pool>::logic_primitive_hypotheses;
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
        leaves_t,
        compositions_t>;
    struct hypotheses_t : hypotheses_base_t {
        using hypotheses_base_t::hypotheses_base_t;
    };

    logic_fit_hypotheses_manifest(kernel_t& kernel,
                                  logic_symbols symbols,
                                  std::vector<uint32_t> variables,
                                  uint32_t point_symbol,
                                  size_t max_decompositions);

    logic_symbols logic_symbols_;
    std::vector<uint32_t> variables_;
    uint32_t point_symbol_;
    logic_connective_evaluator connective_evaluator_;
    leaf_conditions_t leaf_conditions_;
    conditions_t conditions_;
    point_maker_t point_maker_;
    table_finder_t table_finder_;
    logic_parity_solver parity_solver_;
    parities_t parities_;
    logic_cover_finder cover_finder_;
    covers_t covers_;
    primitives_t primitives_;
    leaves_t leaves_;
    compositions_t compositions_;
    hypotheses_t hypotheses_;
};

#endif
