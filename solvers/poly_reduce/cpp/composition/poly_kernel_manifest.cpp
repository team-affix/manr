#include "composition/poly_kernel_manifest.hpp"

poly_kernel_manifest::poly_kernel_manifest(const poly_limits& limits)
    : limits_(limits)
    , symbols_()
    , exprs_()
    , cost_measurer_()
    , poly_symbols_{
          .add = symbols_.intern_symbol("add"),
          .sub = symbols_.intern_symbol("sub"),
          .mul = symbols_.intern_symbol("mul"),
          .pow = symbols_.intern_symbol("pow")}
    , literal_table_()
    , literal_maker_(symbols_, exprs_, literal_table_)
    , arithmetic_(limits.max_terms)
    , linear_factors_(arithmetic_, limits.max_linear_candidates, limits.max_root_divisor,
                      limits.linear_shift_points, limits.max_shifted_terms)
    , divisibility_(limits.divisibility_points)
    , expander_(literal_table_, arithmetic_, arithmetic_, arithmetic_, arithmetic_, poly_symbols_, limits.max_exponent)
    , renderer_(exprs_, literal_maker_, poly_symbols_)
    , horner_(exprs_, literal_maker_, renderer_, poly_symbols_)
    , roots_(arithmetic_, arithmetic_, arithmetic_, arithmetic_, arithmetic_, limits.max_root_starts)
    , parser_(symbols_, exprs_, exprs_, literal_maker_, literal_table_, poly_symbols_)
    , printer_(symbols_, poly_symbols_) {}
