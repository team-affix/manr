#include "composition/poly_kernel_manifest.hpp"

poly_kernel_manifest::poly_kernel_manifest(const poly_limits& limits)
    : limits_(limits)
    , symbols_()
    , numbered_interner_(symbols_)
    , input_interner_(symbols_)
    , exprs_()
    , cost_measurer_()
    , poly_symbols_{
          .add = symbols_.intern_symbol("add"),
          .sub = symbols_.intern_symbol("sub"),
          .mul = symbols_.intern_symbol("mul"),
          .pow = symbols_.intern_symbol("pow")}
    , literal_table_()
    , literal_maker_(symbols_, exprs_, literal_table_)
    , hole_finder_()
    , monomial_multiplier_()
    , degree_splitter_()
    , adder_(limits.max_terms)
    , subtractor_(limits.max_terms)
    , multiplier_(monomial_multiplier_, limits.max_terms)
    , exponentiator_(multiplier_)
    , quotient_finder_(multiplier_, subtractor_, limits.max_terms)
    , gcd_finder_(quotient_finder_, multiplier_, subtractor_, monomial_multiplier_, degree_splitter_)
    , integer_root_finder_()
    , linear_factors_(quotient_finder_, limits.max_linear_candidates, limits.max_root_divisor,
                      limits.linear_shift_points, limits.max_shifted_terms)
    , division_screener_(limits.divisibility_points)
    , polynomial_finder_(literal_table_, adder_, subtractor_, multiplier_, exponentiator_, poly_symbols_,
                         limits.max_exponent)
    , renderer_(exprs_, literal_maker_, poly_symbols_)
    , render_cost_measurer_()
    , horner_(exprs_, literal_maker_, renderer_, poly_symbols_)
    , roots_(adder_, subtractor_, multiplier_, exponentiator_, quotient_finder_, integer_root_finder_,
             limits.max_root_starts)
    , parser_(symbols_, exprs_, exprs_, literal_maker_, literal_table_, poly_symbols_)
    , printer_(symbols_, poly_symbols_) {}
