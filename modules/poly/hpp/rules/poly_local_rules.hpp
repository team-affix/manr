#ifndef POLY_LOCAL_RULES_HPP
#define POLY_LOCAL_RULES_HPP

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>
#include "infrastructure/poly_polynomial_finder.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/poly_symbols.hpp"
#include "value_objects/rewrite.hpp"

// The low-level rules of a commutative ring, each looking only at the node it is handed and its children:
//   fold         two literal operands (and pow of literals) -> literal
//   identity     e+0, 0+e, e-0, e*1, 1*e, e^1 -> e;  e*0, 0*e, e-e -> 0;  e^0 -> 1
//   power        e*e -> e^2;  e^a*e -> e^(a+1);  e*e^a -> e^(a+1);  e^a*e^b -> e^(a+b);  (e^a)^b -> e^(ab)
//   like terms   e+e -> 2e;  c*e+e, e+c*e -> (c+1)e;  c*e-e -> (c-1)e
//   factor       a*b +- a*c, b*a +- c*a, a*b +- c*a, b*a +- a*c -> a*(b +- c)       (shrinks)
//   distribute   a*(b +- c) -> a*b +- a*c;  (b +- c)*a -> b*a +- c*a                (grows)
//   expand       e^n -> e * e^(n-1)                                                (grows)
//   commute      a+b -> b+a;  a*b -> b*a
//   associate    (a+b)+c <-> a+(b+c);  (a*b)*c <-> a*(b*c);  a+(b-c) <-> (a+b)-c;
//                a-(b+c) <-> (a-b)-c;  a-(b-c) -> (a-b)+c
// Together these can reach any equal polynomial, given enough search; detectors exist so search rarely has to.
template<typename IFindLiteralValue, typename IMakeLiteral, typename IMakeFunctor>
struct poly_local_rules {
    poly_local_rules(IFindLiteralValue& find_literal_value,
                     IMakeLiteral& make_literal,
                     IMakeFunctor& make_functor,
                     poly_symbols symbols,
                     uint32_t max_exponent = k_poly_default_max_exponent);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    const expr* make_binary(uint32_t id, const expr* lhs, const expr* rhs);
    const expr* find_operand(const expr* e, uint32_t id, size_t index) const;
    std::optional<integer> find_exponent(const expr* e) const;
    void try_factor(uint32_t sum_id, const expr* lhs, const expr* rhs, std::vector<rewrite>& out);
    static bool matches_literal(const std::optional<integer>& value, const integer& expected);

    IFindLiteralValue& find_literal_value_;
    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    poly_symbols symbols_;
    uint32_t max_exponent_;
};

#define POLY_LOCAL_RULES_TEMPLATE template<typename IFindLiteralValue, typename IMakeLiteral, typename IMakeFunctor>
#define POLY_LOCAL_RULES          poly_local_rules<IFindLiteralValue, IMakeLiteral, IMakeFunctor>

POLY_LOCAL_RULES_TEMPLATE POLY_LOCAL_RULES::poly_local_rules(
    IFindLiteralValue& find_literal_value,
    IMakeLiteral& make_literal,
    IMakeFunctor& make_functor,
    poly_symbols symbols,
    uint32_t max_exponent)
    : find_literal_value_(find_literal_value)
    , make_literal_(make_literal)
    , make_functor_(make_functor)
    , symbols_(symbols)
    , max_exponent_(max_exponent) {}

POLY_LOCAL_RULES_TEMPLATE void POLY_LOCAL_RULES::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.size() != 2)
        return;
    const uint32_t id = functor->id;
    const expr* lhs = functor->args[0];
    const expr* rhs = functor->args[1];
    const bool add = id == symbols_.add;
    const bool sub = id == symbols_.sub;
    const bool mul = id == symbols_.mul;
    const bool pow = id == symbols_.pow;
    if (!add && !sub && !mul && !pow)
        return;
    const std::optional<integer> lhs_value = find_literal_value_.find_value(lhs);
    const std::optional<integer> rhs_value = find_literal_value_.find_value(rhs);

    // fold
    if (lhs_value.has_value() && rhs_value.has_value()) {
        const integer& lhs_literal = lhs_value.value();
        const integer& rhs_literal = rhs_value.value();
        // A power folds only for exponents the polynomial finder also accepts.
        const bool foldable = !pow || (rhs_literal >= 0 && rhs_literal <= max_exponent_);
        if (add)
            out.push_back([result = make_literal_.make_literal(integer(lhs_literal + rhs_literal))]() {
                return result;
            });
        if (sub)
            out.push_back([result = make_literal_.make_literal(integer(lhs_literal - rhs_literal))]() {
                return result;
            });
        if (mul)
            out.push_back([result = make_literal_.make_literal(integer(lhs_literal * rhs_literal))]() {
                return result;
            });
        if (pow && foldable) {
            const integer power = boost::multiprecision::pow(lhs_literal, rhs_literal.convert_to<uint32_t>());
            out.push_back([result = make_literal_.make_literal(power)]() { return result; });
        }
        return;
    }

    // identity
    if ((add || sub) && matches_literal(rhs_value, 0)) out.push_back([lhs]() { return lhs; });
    if (add && matches_literal(lhs_value, 0)) out.push_back([rhs]() { return rhs; });
    if (sub && lhs == rhs) out.push_back([result = make_literal_.make_literal(0)]() { return result; });
    if (mul && matches_literal(rhs_value, 1)) out.push_back([lhs]() { return lhs; });
    if (mul && matches_literal(lhs_value, 1)) out.push_back([rhs]() { return rhs; });
    if (mul && (matches_literal(lhs_value, 0) || matches_literal(rhs_value, 0)))
        out.push_back([result = make_literal_.make_literal(0)]() { return result; });
    if (pow && matches_literal(rhs_value, 1)) out.push_back([lhs]() { return lhs; });
    if (pow && matches_literal(rhs_value, 0))
        out.push_back([result = make_literal_.make_literal(1)]() { return result; });

    // power
    const std::optional<integer> lhs_exponent = find_exponent(lhs);
    const std::optional<integer> rhs_exponent = find_exponent(rhs);
    const expr* lhs_base = find_operand(lhs, symbols_.pow, 0);
    const expr* rhs_base = find_operand(rhs, symbols_.pow, 0);
    if (mul && lhs == rhs)
        out.push_back([result = make_binary(symbols_.pow, lhs, make_literal_.make_literal(2))]() { return result; });
    if (mul && lhs_base != nullptr && lhs_base == rhs && lhs_exponent.has_value()) {
        const expr* exponent = make_literal_.make_literal(integer(lhs_exponent.value() + 1));
        out.push_back([result = make_binary(symbols_.pow, rhs, exponent)]() { return result; });
    }
    if (mul && rhs_base != nullptr && rhs_base == lhs && rhs_exponent.has_value()) {
        const expr* exponent = make_literal_.make_literal(integer(rhs_exponent.value() + 1));
        out.push_back([result = make_binary(symbols_.pow, lhs, exponent)]() { return result; });
    }
    if (mul && lhs_base != nullptr && lhs_base == rhs_base && lhs_exponent.has_value() && rhs_exponent.has_value()) {
        const expr* exponent = make_literal_.make_literal(integer(lhs_exponent.value() + rhs_exponent.value()));
        out.push_back([result = make_binary(symbols_.pow, lhs_base, exponent)]() { return result; });
    }
    if (pow && lhs_base != nullptr && lhs_exponent.has_value() && rhs_value.has_value()) {
        const expr* exponent = make_literal_.make_literal(integer(lhs_exponent.value() * rhs_value.value()));
        out.push_back([result = make_binary(symbols_.pow, lhs_base, exponent)]() { return result; });
    }

    // like terms
    const std::optional<integer> lhs_scale = find_operand(lhs, symbols_.mul, 0) != nullptr
        ? find_literal_value_.find_value(find_operand(lhs, symbols_.mul, 0)) : std::nullopt;
    const std::optional<integer> rhs_scale = find_operand(rhs, symbols_.mul, 0) != nullptr
        ? find_literal_value_.find_value(find_operand(rhs, symbols_.mul, 0)) : std::nullopt;
    if (add && lhs == rhs)
        out.push_back([result = make_binary(symbols_.mul, make_literal_.make_literal(2), lhs)]() { return result; });
    if ((add || sub) && lhs_scale.has_value() && find_operand(lhs, symbols_.mul, 1) == rhs) {
        const expr* scale = make_literal_.make_literal(integer(lhs_scale.value() + (add ? 1 : -1)));
        out.push_back([result = make_binary(symbols_.mul, scale, rhs)]() { return result; });
    }
    if (add && rhs_scale.has_value() && find_operand(rhs, symbols_.mul, 1) == lhs) {
        const expr* scale = make_literal_.make_literal(integer(rhs_scale.value() + 1));
        out.push_back([result = make_binary(symbols_.mul, scale, lhs)]() { return result; });
    }

    // factor
    if (add || sub)
        try_factor(id, lhs, rhs, out);

    // distribute
    const bool rhs_sum = find_operand(rhs, symbols_.add, 0) != nullptr || find_operand(rhs, symbols_.sub, 0) != nullptr;
    const bool lhs_sum = find_operand(lhs, symbols_.add, 0) != nullptr || find_operand(lhs, symbols_.sub, 0) != nullptr;
    if (mul && rhs_sum) {
        const expr::functor& inner = std::get<expr::functor>(rhs->content);
        out.push_back([result = make_binary(inner.id, make_binary(symbols_.mul, lhs, inner.args[0]),
                                            make_binary(symbols_.mul, lhs, inner.args[1]))]() { return result; });
    }
    if (mul && lhs_sum) {
        const expr::functor& inner = std::get<expr::functor>(lhs->content);
        out.push_back([result = make_binary(inner.id, make_binary(symbols_.mul, inner.args[0], rhs),
                                            make_binary(symbols_.mul, inner.args[1], rhs))]() { return result; });
    }

    // expand
    if (pow && rhs_value.has_value() && rhs_value.value() >= 2) {
        const expr* rest = rhs_value.value() == 2
            ? lhs
            : make_binary(symbols_.pow, lhs, make_literal_.make_literal(integer(rhs_value.value() - 1)));
        out.push_back([result = make_binary(symbols_.mul, lhs, rest)]() { return result; });
    }

    // commute
    if (add || mul)
        out.push_back([result = make_binary(id, rhs, lhs)]() { return result; });

    // associate
    for (const uint32_t operation : {symbols_.add, symbols_.mul}) {
        if (id != operation) continue;
        if (find_operand(lhs, operation, 0) != nullptr) {
            const expr* inner = make_binary(operation, find_operand(lhs, operation, 1), rhs);
            out.push_back([result = make_binary(operation, find_operand(lhs, operation, 0), inner)]() {
                return result;
            });
        }
        if (find_operand(rhs, operation, 0) != nullptr) {
            const expr* inner = make_binary(operation, lhs, find_operand(rhs, operation, 0));
            out.push_back([result = make_binary(operation, inner, find_operand(rhs, operation, 1))]() {
                return result;
            });
        }
    }
    if (add && find_operand(rhs, symbols_.sub, 0) != nullptr) {
        const expr* inner = make_binary(symbols_.add, lhs, find_operand(rhs, symbols_.sub, 0));
        out.push_back([result = make_binary(symbols_.sub, inner, find_operand(rhs, symbols_.sub, 1))]() {
            return result;
        });
    }
    if (sub && find_operand(lhs, symbols_.add, 0) != nullptr) {
        const expr* inner = make_binary(symbols_.sub, find_operand(lhs, symbols_.add, 1), rhs);
        out.push_back([result = make_binary(symbols_.add, find_operand(lhs, symbols_.add, 0), inner)]() {
            return result;
        });
    }
    if (sub && find_operand(rhs, symbols_.add, 0) != nullptr) {
        const expr* inner = make_binary(symbols_.sub, lhs, find_operand(rhs, symbols_.add, 0));
        out.push_back([result = make_binary(symbols_.sub, inner, find_operand(rhs, symbols_.add, 1))]() {
            return result;
        });
    }
    if (sub && find_operand(lhs, symbols_.sub, 0) != nullptr) {
        const expr* inner = make_binary(symbols_.add, find_operand(lhs, symbols_.sub, 1), rhs);
        out.push_back([result = make_binary(symbols_.sub, find_operand(lhs, symbols_.sub, 0), inner)]() {
            return result;
        });
    }
    if (sub && find_operand(rhs, symbols_.sub, 0) != nullptr) {
        const expr* inner = make_binary(symbols_.sub, lhs, find_operand(rhs, symbols_.sub, 0));
        out.push_back([result = make_binary(symbols_.add, inner, find_operand(rhs, symbols_.sub, 1))]() {
            return result;
        });
    }
}

POLY_LOCAL_RULES_TEMPLATE const expr* POLY_LOCAL_RULES::make_binary(uint32_t id, const expr* lhs, const expr* rhs) {
    return make_functor_.make_functor(id, {lhs, rhs});
}

// The operand at `index` when e is a binary `id` node, else null.
POLY_LOCAL_RULES_TEMPLATE const expr* POLY_LOCAL_RULES::find_operand(const expr* e, uint32_t id, size_t index) const {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->id != id || functor->args.size() != 2)
        return nullptr;
    return functor->args[index];
}

POLY_LOCAL_RULES_TEMPLATE std::optional<integer> POLY_LOCAL_RULES::find_exponent(const expr* e) const {
    const expr* exponent = find_operand(e, symbols_.pow, 1);
    if (exponent == nullptr)
        return std::nullopt;
    return find_literal_value_.find_value(exponent);
}

POLY_LOCAL_RULES_TEMPLATE bool POLY_LOCAL_RULES::matches_literal(const std::optional<integer>& value,
                                                                 const integer& expected) {
    return value.has_value() && value.value() == expected;
}

POLY_LOCAL_RULES_TEMPLATE void POLY_LOCAL_RULES::try_factor(
    uint32_t sum_id, const expr* lhs, const expr* rhs, std::vector<rewrite>& out) {
    const expr* lhs_left = find_operand(lhs, symbols_.mul, 0);
    const expr* lhs_right = find_operand(lhs, symbols_.mul, 1);
    const expr* rhs_left = find_operand(rhs, symbols_.mul, 0);
    const expr* rhs_right = find_operand(rhs, symbols_.mul, 1);
    if (lhs_left == nullptr || rhs_left == nullptr)
        return;
    if (lhs_left == rhs_left)
        out.push_back([result = make_binary(symbols_.mul, lhs_left, make_binary(sum_id, lhs_right, rhs_right))]() {
            return result;
        });
    if (lhs_right == rhs_right)
        out.push_back([result = make_binary(symbols_.mul, make_binary(sum_id, lhs_left, rhs_left), lhs_right)]() {
            return result;
        });
    if (lhs_left == rhs_right)
        out.push_back([result = make_binary(symbols_.mul, lhs_left, make_binary(sum_id, lhs_right, rhs_left))]() {
            return result;
        });
    if (lhs_right == rhs_left)
        out.push_back([result = make_binary(symbols_.mul, lhs_right, make_binary(sum_id, lhs_left, rhs_right))]() {
            return result;
        });
}

#undef POLY_LOCAL_RULES
#undef POLY_LOCAL_RULES_TEMPLATE

#endif
