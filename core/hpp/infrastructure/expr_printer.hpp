#ifndef EXPR_PRINTER_HPP
#define EXPR_PRINTER_HPP

#include <cstddef>
#include <ostream>
#include <variant>
#include "value_objects/expr.hpp"

// Prints `name(arg, ...)` for functors, the bare name for nullary functors, and `?index` for extension terms.
template<typename IGetSymbolName>
struct expr_printer {
    expr_printer(IGetSymbolName& get_symbol_name);
    void print(std::ostream& out, const expr* e) const;
private:
    IGetSymbolName& get_symbol_name_;
};

#define EXPR_PRINTER_TEMPLATE template<typename IGetSymbolName>
#define EXPR_PRINTER          expr_printer<IGetSymbolName>

EXPR_PRINTER_TEMPLATE EXPR_PRINTER::expr_printer(IGetSymbolName& get_symbol_name)
    : get_symbol_name_(get_symbol_name) {}

EXPR_PRINTER_TEMPLATE void EXPR_PRINTER::print(std::ostream& out, const expr* e) const {
    const expr::var* variable = std::get_if<expr::var>(&e->content);
    if (variable != nullptr) {
        out << '?' << variable->index;
        return;
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    out << get_symbol_name_.name(functor.id);
    if (functor.args.empty())
        return;
    out << '(';
    for (size_t position = 0; position < functor.args.size(); ++position) {
        if (position > 0)
            out << ", ";
        print(out, functor.args[position]);
    }
    out << ')';
}

#undef EXPR_PRINTER
#undef EXPR_PRINTER_TEMPLATE

#endif
