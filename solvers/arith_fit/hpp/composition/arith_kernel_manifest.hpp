#ifndef ARITH_KERNEL_MANIFEST_HPP
#define ARITH_KERNEL_MANIFEST_HPP

#include "infrastructure/arith_literal_maker.hpp"
#include "infrastructure/arith_literal_table.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_printer.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/symbol_table.hpp"
#include "value_objects/arith_symbols.hpp"

// Everything about integer arithmetic that is not a rule or a search: the pool, symbols, literals and a printer.
// Every arithmetic solver owns one.
struct arith_kernel_manifest {
    struct literal_maker_t : arith_literal_maker<symbol_table, expr_pool, arith_literal_table> {
        using arith_literal_maker<symbol_table, expr_pool, arith_literal_table>::arith_literal_maker;
    };
    struct printer_t : expr_printer<symbol_table> {
        using expr_printer<symbol_table>::expr_printer;
    };

    arith_kernel_manifest();

    symbol_table symbols_;
    expr_pool exprs_;
    expr_cost_measurer cost_measurer_;
    arith_symbols arith_symbols_;
    arith_literal_table literal_table_;
    literal_maker_t literal_maker_;
    printer_t printer_;
};

#endif
