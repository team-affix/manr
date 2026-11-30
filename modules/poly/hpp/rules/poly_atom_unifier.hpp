#ifndef POLY_ATOM_UNIFIER_HPP
#define POLY_ATOM_UNIFIER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/poly_polynomial.hpp"
#include "value_objects/poly_symbols.hpp"
#include "value_objects/rewrite.hpp"

// Root rule (it binds holes, so it must see every occurrence: apply it through `hole_scope_detector`): binds the holes
// of an atom (a term outside polynomial algebra, such as `exp(?0, n)` or `prime(n + ?0)`) so that it becomes another
// atom of the expression with the same head and no holes, and proposes the result when that makes the whole smaller.
// Arguments match when equal, when one is a hole (bound to the other), or when their difference is linear in one hole
// with a constant coefficient (`n + ?0` against `n` binds `?0 = 0`). The result is the expression with the bindings,
// each unified atom made the same as its partner, then read as a polynomial over its atoms (each atom stands for one
// of `atom_symbols`, each remaining hole for one of `hole_symbols`), so `exp(2, n) - exp(?0, n)` is 0 with `?0 = 2`.
// This is unification run on the atoms the polynomial rules cannot see into, generic over every domain's terms.
template<typename IFindPolynomial, typename ISubtractPolynomials, typename IFindQuotient, typename IRender,
         typename IMakeFunctor, typename IMakeVar, typename IMeasureCost, typename IFindHole>
struct poly_atom_unifier {
    poly_atom_unifier(IFindPolynomial& find_polynomial,
                      ISubtractPolynomials& subtract_polynomials,
                      IFindQuotient& find_quotient,
                      IRender& render,
                      IMakeFunctor& make_functor,
                      IMakeVar& make_var,
                      IMeasureCost& measure_cost,
                      IFindHole& find_hole,
                      poly_symbols symbols,
                      std::vector<uint32_t> hole_symbols,
                      std::vector<uint32_t> atom_symbols);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    using bindings_t = std::map<uint32_t, const expr*>;

    void collect_atoms(const expr* e, std::vector<const expr*>& atoms) const;
    bool match(const expr* pattern, const expr* target, bindings_t& bindings);
    const expr* substitute(const expr* e, const bindings_t& bindings);
    const expr* replace(const expr* e, const expr* from, const expr* to);
    const expr* fill_holes(const expr* e, const std::map<const expr*, uint32_t>& atoms, bool& known);
    const expr* unfill_holes(const expr* e, const std::map<uint32_t, const expr*>& atoms);
    const expr* normalize(const expr* e);

    IFindPolynomial& find_polynomial_;
    ISubtractPolynomials& subtract_polynomials_;
    IFindQuotient& find_quotient_;
    IRender& render_;
    IMakeFunctor& make_functor_;
    IMakeVar& make_var_;
    IMeasureCost& measure_cost_;
    IFindHole& find_hole_;
    poly_symbols symbols_;
    std::vector<uint32_t> hole_symbols_;
    std::vector<uint32_t> atom_symbols_;
};

#define POLY_ATOM_UNIFIER_TEMPLATE                                                                              \
    template<typename IFindPolynomial, typename ISubtractPolynomials, typename IFindQuotient, typename IRender, \
             typename IMakeFunctor, typename IMakeVar, typename IMeasureCost, typename IFindHole>
#define POLY_ATOM_UNIFIER                                                                                 \
    poly_atom_unifier<IFindPolynomial, ISubtractPolynomials, IFindQuotient, IRender, IMakeFunctor, IMakeVar, \
                      IMeasureCost, IFindHole>

POLY_ATOM_UNIFIER_TEMPLATE POLY_ATOM_UNIFIER::poly_atom_unifier(IFindPolynomial& find_polynomial,
                                                                ISubtractPolynomials& subtract_polynomials,
                                                                IFindQuotient& find_quotient,
                                                                IRender& render,
                                                                IMakeFunctor& make_functor,
                                                                IMakeVar& make_var,
                                                                IMeasureCost& measure_cost,
                                                                IFindHole& find_hole,
                                                                poly_symbols symbols,
                                                                std::vector<uint32_t> hole_symbols,
                                                                std::vector<uint32_t> atom_symbols)
    : find_polynomial_(find_polynomial)
    , subtract_polynomials_(subtract_polynomials)
    , find_quotient_(find_quotient)
    , render_(render)
    , make_functor_(make_functor)
    , make_var_(make_var)
    , measure_cost_(measure_cost)
    , find_hole_(find_hole)
    , symbols_(symbols)
    , hole_symbols_(std::move(hole_symbols))
    , atom_symbols_(std::move(atom_symbols)) {}

POLY_ATOM_UNIFIER_TEMPLATE void POLY_ATOM_UNIFIER::detect(const expr* e, std::vector<rewrite>& out) {
    if (find_hole_.find_hole(e) == nullptr)
        return;
    std::vector<const expr*> atoms;
    collect_atoms(e, atoms);
    if (atoms.size() < 2)
        return;
    const size_t cost = measure_cost_.measure_cost(e);
    std::set<const expr*> proposed;
    for (const expr* holed : atoms) {
        if (find_hole_.find_hole(holed) == nullptr)
            continue;
        const expr::functor& pattern = std::get<expr::functor>(holed->content);
        for (const expr* ground : atoms) {
            const expr::functor& target = std::get<expr::functor>(ground->content);
            const bool ground_holds_hole = find_hole_.find_hole(ground) != nullptr;
            if (ground_holds_hole || target.id != pattern.id || target.args.size() != pattern.args.size())
                continue;
            bindings_t bindings;
            bool matched = true;
            for (size_t position = 0; position < pattern.args.size() && matched; ++position)
                matched = match(pattern.args[position], target.args[position], bindings);
            if (!matched)
                continue;
            const expr* bound = replace(substitute(e, bindings), substitute(holed, bindings), ground);
            const expr* result = normalize(bound);
            if (result == nullptr)
                continue;
            const bool smaller = measure_cost_.measure_cost(result) < cost;
            if (!smaller || !proposed.insert(result).second)
                continue;
            out.push_back([result]() { return result; });
        }
    }
}

// The atoms of e: its subterms outside polynomial algebra (functors with arguments other than + - * ^), not entered.
POLY_ATOM_UNIFIER_TEMPLATE void POLY_ATOM_UNIFIER::collect_atoms(const expr* e, std::vector<const expr*>& atoms) const {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return;
    const bool algebra = functor->id == symbols_.add || functor->id == symbols_.sub || functor->id == symbols_.mul
                         || functor->id == symbols_.pow;
    if (!algebra) {
        if (std::find(atoms.begin(), atoms.end(), e) == atoms.end())
            atoms.push_back(e);
        return;
    }
    for (const expr* arg : functor->args)
        collect_atoms(arg, atoms);
}

// Extends the bindings so the pattern means the target: equal, a hole bound to the target, or a difference linear in
// one hole with a constant coefficient, solved exactly.
POLY_ATOM_UNIFIER_TEMPLATE bool POLY_ATOM_UNIFIER::match(const expr* pattern, const expr* target,
                                                         bindings_t& bindings) {
    const expr* bound = substitute(pattern, bindings);
    if (bound == target)
        return true;
    const expr::var* hole = std::get_if<expr::var>(&bound->content);
    if (hole != nullptr) {
        bindings.emplace(hole->index, target);
        return true;
    }
    if (find_hole_.find_hole(bound) == nullptr)
        return false;
    bool known = true;
    const expr* filled = fill_holes(bound, {}, known);
    const std::optional<poly_polynomial> left = known ? find_polynomial_.find_polynomial(filled) : std::nullopt;
    const std::optional<poly_polynomial> right = find_polynomial_.find_polynomial(target);
    if (!left.has_value() || !right.has_value())
        return false;
    const std::optional<poly_polynomial> difference = subtract_polynomials_.subtract(left.value(), right.value());
    if (!difference.has_value())
        return false;
    // difference = c1 * h + c0, c1 a constant, h the only hole
    std::optional<size_t> hole_index;
    integer slope = 0;
    poly_polynomial rest;
    for (const auto& [monomial, coefficient] : difference.value().terms) {
        std::optional<size_t> found;
        for (const poly_power& power : monomial.powers) {
            const auto symbol = std::find(hole_symbols_.begin(), hole_symbols_.end(), power.variable);
            if (symbol != hole_symbols_.end())
                found = static_cast<size_t>(symbol - hole_symbols_.begin());
        }
        if (!found.has_value()) {
            rest.terms.emplace(monomial, coefficient);
            continue;
        }
        const bool linear = monomial.powers.size() == 1 && monomial.powers[0].exponent == 1;
        const bool second_hole = hole_index.has_value() && hole_index.value() != found.value();
        if (!linear || second_hole)
            return false;
        hole_index = found;
        slope = coefficient;
    }
    if (!hole_index.has_value())
        return false;
    poly_polynomial negated;
    for (const auto& [monomial, coefficient] : rest.terms)
        negated.terms.emplace(monomial, integer(-coefficient));
    const std::optional<poly_polynomial> value =
        find_quotient_.find_quotient(negated, poly_polynomial{.terms = {{poly_monomial{}, slope}}});
    if (!value.has_value())
        return false;
    bindings.emplace(static_cast<uint32_t>(hole_index.value()), render_.render(value.value()));
    return true;
}

POLY_ATOM_UNIFIER_TEMPLATE const expr* POLY_ATOM_UNIFIER::substitute(const expr* e, const bindings_t& bindings) {
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr) {
        const auto bound = bindings.find(hole->index);
        return bound == bindings.end() ? e : bound->second;
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    if (functor.args.empty() || bindings.empty())
        return e;
    std::vector<const expr*> args;
    args.reserve(functor.args.size());
    for (const expr* arg : functor.args)
        args.push_back(substitute(arg, bindings));
    return make_functor_.make_functor(functor.id, args);
}

// e with every occurrence of `from` as `to`
POLY_ATOM_UNIFIER_TEMPLATE const expr* POLY_ATOM_UNIFIER::replace(const expr* e, const expr* from, const expr* to) {
    if (e == from)
        return to;
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return e;
    std::vector<const expr*> args;
    args.reserve(functor->args.size());
    for (const expr* arg : functor->args)
        args.push_back(replace(arg, from, to));
    return make_functor_.make_functor(functor->id, args);
}

// e with each hole `?k` as the variable `hole_symbols[k]` and each given atom as its variable; `known` false for a hole
// past the hole symbols
POLY_ATOM_UNIFIER_TEMPLATE const expr* POLY_ATOM_UNIFIER::fill_holes(const expr* e,
                                                                     const std::map<const expr*, uint32_t>& atoms,
                                                                     bool& known) {
    const auto atom = atoms.find(e);
    if (atom != atoms.end())
        return make_functor_.make_functor(atom->second, {});
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr) {
        known = known && hole->index < hole_symbols_.size();
        return known ? make_functor_.make_functor(hole_symbols_[hole->index], {}) : e;
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    if (functor.args.empty())
        return e;
    std::vector<const expr*> args;
    args.reserve(functor.args.size());
    for (const expr* arg : functor.args)
        args.push_back(fill_holes(arg, atoms, known));
    return make_functor_.make_functor(functor.id, args);
}

// the mirror of fill_holes: each atom variable back to its atom, each hole variable back to `?k`
POLY_ATOM_UNIFIER_TEMPLATE const expr* POLY_ATOM_UNIFIER::unfill_holes(const expr* e,
                                                                       const std::map<uint32_t, const expr*>& atoms) {
    const expr::functor& functor = std::get<expr::functor>(e->content);
    if (functor.args.empty()) {
        const auto atom = atoms.find(functor.id);
        if (atom != atoms.end())
            return atom->second;
        const auto symbol = std::find(hole_symbols_.begin(), hole_symbols_.end(), functor.id);
        if (symbol == hole_symbols_.end())
            return e;
        return make_var_.make_var(static_cast<uint32_t>(symbol - hole_symbols_.begin()));
    }
    std::vector<const expr*> args;
    args.reserve(functor.args.size());
    for (const expr* arg : functor.args)
        args.push_back(unfill_holes(arg, atoms));
    return make_functor_.make_functor(functor.id, args);
}

// e read as a polynomial over its atoms and holes and rendered back; nullptr when it is not one, or holds more atoms
// than there are atom symbols
POLY_ATOM_UNIFIER_TEMPLATE const expr* POLY_ATOM_UNIFIER::normalize(const expr* e) {
    std::vector<const expr*> atoms;
    collect_atoms(e, atoms);
    if (atoms.size() > atom_symbols_.size())
        return nullptr;
    std::map<const expr*, uint32_t> to_symbol;
    std::map<uint32_t, const expr*> to_atom;
    for (size_t index = 0; index < atoms.size(); ++index) {
        to_symbol.emplace(atoms[index], atom_symbols_[index]);
        to_atom.emplace(atom_symbols_[index], atoms[index]);
    }
    bool known = true;
    const expr* filled = fill_holes(e, to_symbol, known);
    const std::optional<poly_polynomial> polynomial = known ? find_polynomial_.find_polynomial(filled) : std::nullopt;
    if (!polynomial.has_value())
        return nullptr;
    return unfill_holes(render_.render(polynomial.value()), to_atom);
}

#undef POLY_ATOM_UNIFIER
#undef POLY_ATOM_UNIFIER_TEMPLATE

#endif
