#include "composition/poly_rules_manifest.hpp"

poly_rules_manifest::poly_rules_manifest(kernel_t& kernel)
    : rat_symbols_{.quotient = kernel.symbols_.intern_symbol("div")}
    , hole_symbols_(kernel.numbered_interner_.intern_numbered("hole_", k_hole_symbols))
    , linear_solver_()
    , low_level_(kernel.literal_table_, kernel.literal_maker_, kernel.exprs_, kernel.poly_symbols_,
                 kernel.limits_.max_exponent)
    , collector_(kernel.polynomial_finder_, kernel.renderer_, kernel.render_cost_measurer_, kernel.cost_measurer_)
    , horner_(kernel.polynomial_finder_, kernel.horner_, kernel.cost_measurer_)
    , factor_(kernel.polynomial_finder_, kernel.division_screener_, kernel.quotient_finder_, kernel.linear_factors_,
              kernel.renderer_, kernel.render_cost_measurer_, kernel.exprs_, kernel.cost_measurer_,
              kernel.poly_symbols_, kernel.limits_.max_factor_candidates, kernel.limits_.max_constant_divisors,
              kernel.limits_.max_constant_divisor)
    , power_(kernel.polynomial_finder_, kernel.roots_, kernel.renderer_, kernel.render_cost_measurer_, kernel.exprs_,
             kernel.literal_maker_,
             kernel.cost_measurer_, kernel.poly_symbols_, kernel.limits_.max_power_degree)
    , splitter_(kernel.polynomial_finder_, kernel.renderer_, kernel.exprs_, kernel.literal_maker_, kernel.poly_symbols_)
    , like_terms_(kernel.polynomial_finder_, kernel.literal_table_, kernel.exprs_, kernel.literal_maker_, kernel.cost_measurer_,
                  kernel.poly_symbols_)
    , quotients_(kernel.polynomial_finder_, kernel.quotient_finder_, kernel.gcd_finder_, kernel.renderer_,
                 kernel.exprs_, kernel.cost_measurer_, rat_symbols_)
    , fractions_(kernel.polynomial_finder_, kernel.adder_, kernel.subtractor_, kernel.multiplier_,
                 kernel.exponentiator_, kernel.quotient_finder_, kernel.gcd_finder_, kernel.literal_table_,
                 kernel.renderer_, kernel.exprs_, kernel.cost_measurer_, rat_symbols_, kernel.poly_symbols_)
    , holes_(kernel.polynomial_finder_, kernel.renderer_, kernel.render_cost_measurer_, kernel.adder_,
             kernel.multiplier_, kernel.exponentiator_, kernel.quotient_finder_, kernel.roots_, kernel.degree_splitter_, kernel.exprs_,
             kernel.exprs_, kernel.cost_measurer_, linear_solver_, kernel.hole_finder_, hole_symbols_)
    , quotient_holes_(kernel.polynomial_finder_, kernel.quotient_finder_, linear_solver_, kernel.renderer_, kernel.exprs_,
                      kernel.cost_measurer_, rat_symbols_, hole_symbols_)
    , quotient_hole_scopes_(quotient_holes_, kernel.exprs_)
    , local_rules_(low_level_, collector_, horner_, factor_, power_, splitter_, like_terms_, quotients_, fractions_)
    , root_rules_(holes_, quotient_hole_scopes_)
    , subterms_(local_rules_, kernel.exprs_)
    , rules_(subterms_, root_rules_) {}
