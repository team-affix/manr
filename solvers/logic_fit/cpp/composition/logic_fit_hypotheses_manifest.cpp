#include "composition/logic_fit_hypotheses_manifest.hpp"
#include <utility>

logic_fit_hypotheses_manifest::logic_fit_hypotheses_manifest(kernel_t& kernel,
                                                             logic_symbols symbols,
                                                             std::vector<uint32_t> variables,
                                                             uint32_t point_symbol,
                                                             size_t max_decompositions)
    : logic_symbols_(symbols)
    , variables_(std::move(variables))
    , point_symbol_(point_symbol)
    , connective_evaluator_(logic_symbols_)
    , leaf_conditions_(kernel.literal_table_, variables_)
    , conditions_(leaf_conditions_, connective_evaluator_, logic_symbols_)
    , point_maker_(kernel.literal_maker_, kernel.exprs_, point_symbol_)
    , table_finder_(kernel.literal_table_, variables_.size())
    , parity_solver_()
    , parities_(table_finder_, parity_solver_, kernel.exprs_, logic_symbols_, variables_)
    , cover_finder_(k_logic_default_max_cover_width)
    , covers_(table_finder_, cover_finder_, kernel.exprs_, logic_symbols_, variables_)
    , primitives_(table_finder_, connective_evaluator_, kernel.exprs_, logic_symbols_, variables_)
    , leaves_(parities_, covers_, primitives_)
    , compositions_(leaves_, table_finder_, conditions_, kernel.cost_measurer_, kernel.literal_maker_, point_maker_,
                    kernel.exprs_, logic_symbols_, variables_, max_decompositions)
    , hypotheses_(leaves_, compositions_) {}
