#include "composition/poly_fit_hypotheses_manifest.hpp"

poly_fit_hypotheses_manifest::poly_fit_hypotheses_manifest(
    kernel_t& kernel,
    const std::vector<std::string>& variables,
    const poly_fit_limits& fit_limits,
    pw_symbols symbols,
    uint32_t point_symbol,
    uint32_t less_symbol)
    : variables_(intern_variables(kernel, variables))
    , equal_symbol_(kernel.symbols_.intern_symbol("eq"))
    , modulo_symbol_(kernel.symbols_.intern_symbol("mod"))
    , converter_(kernel.literal_maker_, kernel.exprs_, kernel.literal_table_, point_symbol, variables_.size())
    , interpolator_(variables_, fit_limits.max_unknowns)
    , evaluator_(kernel.expander_, kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, kernel.poly_symbols_,
                 variables_)
    , conditions_(evaluator_, kernel.literal_table_, less_symbol, equal_symbol_, modulo_symbol_)
    , pw_evaluator_(evaluator_, conditions_, symbols)
    , constants_(kernel.cost_measurer_)
    , interpolations_(converter_, interpolator_, interpolator_, kernel.renderer_, fit_limits.max_degree,
                      fit_limits.max_starts)
    , splits_(converter_, interpolator_, interpolator_, kernel.renderer_, kernel.cost_measurer_, kernel.literal_maker_,
              kernel.exprs_, variables_, symbols, less_symbol, fit_limits.max_degree, fit_limits.max_starts)
    , residues_(converter_, interpolator_, interpolator_, kernel.renderer_, kernel.literal_maker_, kernel.exprs_,
                variables_[0], symbols, equal_symbol_, modulo_symbol_, fit_limits.max_degree)
    , hypotheses_(constants_, interpolations_, splits_, residues_) {}

std::vector<uint32_t> poly_fit_hypotheses_manifest::intern_variables(
    kernel_t& kernel, const std::vector<std::string>& variables) {
    std::vector<uint32_t> ids;
    ids.reserve(variables.size());
    for (const std::string& variable : variables)
        ids.push_back(kernel.symbols_.intern_symbol(variable));
    return ids;
}
