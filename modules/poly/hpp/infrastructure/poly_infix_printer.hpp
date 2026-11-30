#ifndef POLY_INFIX_PRINTER_HPP
#define POLY_INFIX_PRINTER_HPP

#include <cstddef>
#include <ostream>
#include <string>
#include <variant>
#include "value_objects/expr.hpp"
#include "value_objects/poly_symbols.hpp"

// Prints in the infix syntax `poly_parser` reads, with only the parentheses needed for the tree to parse back to
// itself: a right operand of the same precedence is parenthesized, so `a - (b - c)` and `a + (b + c)` survive.
// Negative literals are parenthesized everywhere but the start.
template<typename IGetSymbolName>
struct poly_infix_printer {
    poly_infix_printer(IGetSymbolName& get_symbol_name, poly_symbols symbols);
    void print(std::ostream& stream, const expr* e) const;
private:
    void print_at(std::ostream& stream, const expr* e, int context, bool leading) const;
    void print_prefix(std::ostream& stream, const expr::functor& functor) const;

    static constexpr int k_sum_precedence = 1;
    static constexpr int k_product_precedence = 2;
    static constexpr int k_power_precedence = 3;
    static constexpr int k_atom_precedence = 4;

    IGetSymbolName& get_symbol_name_;
    poly_symbols symbols_;
};

#define POLY_INFIX_PRINTER_TEMPLATE template<typename IGetSymbolName>
#define POLY_INFIX_PRINTER          poly_infix_printer<IGetSymbolName>

POLY_INFIX_PRINTER_TEMPLATE POLY_INFIX_PRINTER::poly_infix_printer(IGetSymbolName& get_symbol_name,
                                                                  poly_symbols symbols)
    : get_symbol_name_(get_symbol_name)
    , symbols_(symbols) {}

POLY_INFIX_PRINTER_TEMPLATE void POLY_INFIX_PRINTER::print(std::ostream& stream, const expr* e) const {
    print_at(stream, e, 0, true);
}

// `context` is the least precedence that prints without parentheses: 1 sum, 2 product, 3 power base, 4 atom.
POLY_INFIX_PRINTER_TEMPLATE void POLY_INFIX_PRINTER::print_at(
    std::ostream& stream, const expr* e, int context, bool leading) const {
    if (const expr::var* variable = std::get_if<expr::var>(&e->content)) {
        stream << '?' << variable->index;
        return;
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    if (functor.args.empty()) {
        const std::string& name = get_symbol_name_.name(functor.id);
        const bool negative = name.size() > 1 && name[0] == '-';
        const bool wrap = negative && !(leading && context <= k_product_precedence);
        stream << (wrap ? "(" : "") << name << (wrap ? ")" : "");
        return;
    }
    // the quotient `div` prints as `/`, at the precedence of `*`, as the parser reads it
    const bool quotient = functor.args.size() == 2 && get_symbol_name_.name(functor.id) == "div";
    const bool operation = functor.id == symbols_.add || functor.id == symbols_.sub || functor.id == symbols_.mul
                        || functor.id == symbols_.pow;
    const bool algebra = quotient || (functor.args.size() == 2 && operation);
    if (!algebra) {
        print_prefix(stream, functor);
        return;
    }
    const bool sum = functor.id == symbols_.add || functor.id == symbols_.sub;
    const bool product = functor.id == symbols_.mul || quotient;
    const int precedence = sum ? k_sum_precedence : product ? k_product_precedence : k_power_precedence;
    const bool power = precedence == k_power_precedence;
    const bool wrap = precedence < context;
    const bool inner_leading = wrap || leading;
    if (wrap)
        stream << '(';
    const char* operator_text = quotient                     ? " / "
                                : functor.id == symbols_.add ? " + "
                                : functor.id == symbols_.sub ? " - "
                                : functor.id == symbols_.mul ? " * "
                                                             : "^";
    print_at(stream, functor.args[0], power ? k_atom_precedence : precedence, inner_leading);
    stream << operator_text;
    print_at(stream, functor.args[1], power ? k_atom_precedence : precedence + 1, false);
    if (wrap)
        stream << ')';
}

// Any other functor (a piecewise, a data point) prints in prefix form.
POLY_INFIX_PRINTER_TEMPLATE void POLY_INFIX_PRINTER::print_prefix(std::ostream& stream,
                                                                  const expr::functor& functor) const {
    stream << get_symbol_name_.name(functor.id) << '(';
    for (size_t index = 0; index < functor.args.size(); ++index) {
        stream << (index == 0 ? "" : ", ");
        print_at(stream, functor.args[index], 0, true);
    }
    stream << ')';
}

#undef POLY_INFIX_PRINTER
#undef POLY_INFIX_PRINTER_TEMPLATE

#endif
