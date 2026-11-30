#ifndef LOGIC_SIMPLIFIER_HPP
#define LOGIC_SIMPLIFIER_HPP

#include <cstddef>
#include <map>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/logic_symbols.hpp"
#include "value_objects/rewrite.hpp"

// Local rule: the laws of Boolean algebra, as rewrites that work at any width because they read structure, not truth
// tables. The operands below are any subformulas, not only inputs. Each rewrite makes the node smaller.
//
//   constants        and(a, 1) = a, and(a, 0) = 0, or(a, 0) = a, or(a, 1) = 1, xor(a, 0) = a, xor(a, 1) = not(a),
//                    xnor(a, 1) = a, xnor(a, 0) = not(a), not(0) = 1, not(1) = 0, imp(0, a) = imp(a, 1) = 1,
//                    imp(1, a) = a, imp(a, 0) = not(a), maj(a, b, 0) = and(a, b), maj(a, b, 1) = or(a, b)
//   involution       not(not(a)) = a
//   negated forms    not(and) = nand, not(or) = nor, not(xor) = xnor, and back; xor(not(a), b) = xnor(a, b),
//                    xor(not(a), not(b)) = xor(a, b), xnor(not(a), b) = xor(a, b); not(maj(a, b, c)) =
//                    maj(a', b', c') and not(mux(s, a, b)) = mux(s, a', b') when every operand x has a complement x'
//                    no larger (a negation's operand, the opposite connective, the other constant)
//   De Morgan        and(not(a), not(b)) = nor(a, b), or(not(a), not(b)) = nand(a, b), or(not(a), b) = imp(a, b)
//   idempotence      and(a, a) = or(a, a) = a; maj(a, a, b) = a
//   complement       and(a, not(a)) = 0, or(a, not(a)) = 1, xor(a, a) = 0, xnor(a, a) = 1, xor(a, not(a)) = 1,
//                    maj(a, not(a), b) = b
//   absorption       and(a, or(a, b)) = a, or(a, and(a, b)) = a
//   xor chains       the operands of a nest of `xor`s, where two equal operands cancel (parity at any width)
//   expansions       or(and(a, not(b)), and(not(a), b)) = xor(a, b), or(and(a, b), and(not(a), not(b))) = xnor(a, b),
//                    or(and(a, or(b, c)), and(b, c)) = maj(a, b, c), or(and(s, a), and(not(s), b)) = mux(s, a, b)
//   multiplexer      mux(s, a, a) = a, mux(not(s), a, b) = mux(s, b, a), mux(s, 1, 0) = s, mux(s, 0, 1) = not(s),
//                    mux(s, 1, b) = or(s, b), mux(s, a, 1) = imp(s, a), mux(s, a, 0) = and(s, a),
//                    mux(s, s, b) = or(s, b), mux(s, a, s) = and(s, a)
//
// Commutative connectives are matched in either order.
template<typename IFindLiteralValue, typename IMakeLiteral, typename IMakeFunctor>
struct logic_simplifier {
    logic_simplifier(IFindLiteralValue& find_literal_value,
                     IMakeLiteral& make_literal,
                     IMakeFunctor& make_functor,
                     logic_symbols symbols);
    void detect(const expr* e, std::vector<rewrite>& out);
private:
    const expr* find_simplification(const expr::functor& functor);
    const expr* simplify_constant(const expr::functor& functor);
    const expr* simplify_negation(const expr::functor& functor);
    const expr* simplify_multiplexer(const expr::functor& functor);
    const expr* simplify_majority(const expr::functor& functor);
    const expr* simplify_binary(uint32_t id, const expr* left, const expr* right);
    const expr* simplify_expansion(const expr* left, const expr* right);
    const expr* simplify_chain(const expr* e);
    void collect_chain(const expr* e, std::vector<const expr*>& operands) const;
    std::optional<bool> find_truth(const expr* e) const;
    const expr* find_negated(const expr* e) const;
    const expr* find_complement(const expr* e);
    bool is_functor(const expr* e, uint32_t id, size_t arity) const;
    const expr* make_connective(uint32_t id, std::vector<const expr*> args);
    const expr* negate(const expr* e);

    IFindLiteralValue& find_literal_value_;
    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    logic_symbols symbols_;
};

#define LOGIC_SIMPLIFIER_TEMPLATE template<typename IFindLiteralValue, typename IMakeLiteral, typename IMakeFunctor>
#define LOGIC_SIMPLIFIER          logic_simplifier<IFindLiteralValue, IMakeLiteral, IMakeFunctor>

LOGIC_SIMPLIFIER_TEMPLATE LOGIC_SIMPLIFIER::logic_simplifier(IFindLiteralValue& find_literal_value,
                                                              IMakeLiteral& make_literal,
                                                              IMakeFunctor& make_functor,
                                                              logic_symbols symbols)
    : find_literal_value_(find_literal_value)
    , make_literal_(make_literal)
    , make_functor_(make_functor)
    , symbols_(symbols) {}

LOGIC_SIMPLIFIER_TEMPLATE void LOGIC_SIMPLIFIER::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return;
    const expr* simpler = find_simplification(*functor);
    if (simpler == nullptr || simpler == e)
        return;
    out.push_back([simpler]() { return simpler; });
}

LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::find_simplification(const expr::functor& functor) {
    const expr* constant = simplify_constant(functor);
    if (constant != nullptr)
        return constant;
    if (functor.id == symbols_.negation && functor.args.size() == 1)
        return simplify_negation(functor);
    if (functor.id == symbols_.multiplexer && functor.args.size() == 3)
        return simplify_multiplexer(functor);
    if (functor.id == symbols_.majority && functor.args.size() == 3)
        return simplify_majority(functor);
    if (functor.args.size() != 2)
        return nullptr;
    if (functor.id == symbols_.exclusion) {
        const expr* chain = simplify_chain(make_connective(functor.id, functor.args));
        if (chain != nullptr)
            return chain;
    }
    const expr* simpler = simplify_binary(functor.id, functor.args[0], functor.args[1]);
    const bool symmetric = functor.id != symbols_.implication;
    if (simpler == nullptr && symmetric)
        simpler = simplify_binary(functor.id, functor.args[1], functor.args[0]);
    return simpler;
}

// A connective with a constant operand, or every operand constant.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_constant(const expr::functor& functor) {
    const expr* one = make_literal_.make_literal(integer(1));
    const expr* zero = make_literal_.make_literal(integer(0));
    if (functor.id == symbols_.negation && functor.args.size() == 1) {
        const std::optional<bool> truth = find_truth(functor.args[0]);
        if (!truth.has_value())
            return nullptr;
        return truth.value() ? zero : one;
    }
    const bool majority = functor.id == symbols_.majority && functor.args.size() == 3;
    if (!majority && functor.args.size() != 2)
        return nullptr;
    for (size_t position = 0; position < functor.args.size(); ++position) {
        const std::optional<bool> truth = find_truth(functor.args[position]);
        if (!truth.has_value())
            continue;
        const bool on = truth.value();
        if (majority) {
            const expr* first = functor.args[position == 0 ? 1 : 0];
            const expr* second = functor.args[position == 2 ? 1 : 2];
            return make_connective(on ? symbols_.disjunction : symbols_.conjunction, {first, second});
        }
        const expr* other = functor.args[1 - position];
        if (functor.id == symbols_.conjunction)
            return on ? other : zero;
        if (functor.id == symbols_.disjunction)
            return on ? one : other;
        if (functor.id == symbols_.exclusion)
            return on ? negate(other) : other;
        if (functor.id == symbols_.equivalence)
            return on ? other : negate(other);
        if (functor.id == symbols_.alternative_denial)
            return on ? negate(other) : one;
        if (functor.id == symbols_.joint_denial)
            return on ? zero : negate(other);
        if (functor.id != symbols_.implication)
            return nullptr;
        // imp(premise, conclusion)
        if (position == 0)
            return on ? other : one;
        return on ? one : negate(other);
    }
    return nullptr;
}

// not(not(a)), not of a binary connective, and not of a maj or a mux with every operand complemented.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_negation(const expr::functor& functor) {
    const expr* inner = functor.args[0];
    const expr* twice = find_negated(inner);
    if (twice != nullptr)
        return twice;
    const expr::functor* inner_functor = std::get_if<expr::functor>(&inner->content);
    if (inner_functor == nullptr)
        return nullptr;
    if (inner_functor->args.size() == 2)
        return find_complement(inner);
    const bool self_dual = inner_functor->args.size() == 3
                           && (inner_functor->id == symbols_.majority || inner_functor->id == symbols_.multiplexer);
    if (!self_dual)
        return nullptr;
    // the selector of a mux keeps its polarity; every other operand is complemented
    std::vector<const expr*> complements;
    for (size_t position = 0; position < 3; ++position) {
        const bool kept = inner_functor->id == symbols_.multiplexer && position == 0;
        const expr* complement = kept ? inner_functor->args[0] : find_complement(inner_functor->args[position]);
        if (complement == nullptr)
            return nullptr;
        complements.push_back(complement);
    }
    return make_connective(inner_functor->id, complements);
}

LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_multiplexer(const expr::functor& functor) {
    const expr* select = functor.args[0];
    const expr* then = functor.args[1];
    const expr* otherwise = functor.args[2];
    if (then == otherwise)
        return then;
    const expr* inner = find_negated(select);
    if (inner != nullptr)
        return make_connective(symbols_.multiplexer, {inner, otherwise, then});
    const std::optional<bool> then_truth = find_truth(then);
    const std::optional<bool> otherwise_truth = find_truth(otherwise);
    if (then_truth.has_value() && otherwise_truth.has_value())
        return then_truth.value() ? select : negate(select);
    if (then_truth.has_value() && then_truth.value())
        return make_connective(symbols_.disjunction, {select, otherwise});
    if (otherwise_truth.has_value())
        return otherwise_truth.value() ? make_connective(symbols_.implication, {select, then})
                                       : make_connective(symbols_.conjunction, {select, then});
    if (then == select)
        return make_connective(symbols_.disjunction, {select, otherwise});
    if (otherwise == select)
        return make_connective(symbols_.conjunction, {select, then});
    return nullptr;
}

// maj(a, a, b) = a and maj(a, not(a), b) = b, in any order.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_majority(const expr::functor& functor) {
    for (size_t first = 0; first < 3; ++first)
        for (size_t second = first + 1; second < 3; ++second) {
            const expr* other = functor.args[3 - first - second];
            if (functor.args[first] == functor.args[second])
                return functor.args[first];
            const bool complementary = find_negated(functor.args[first]) == functor.args[second]
                                       || find_negated(functor.args[second]) == functor.args[first];
            if (complementary)
                return other;
        }
    return nullptr;
}

// The laws whose left operand is `left`, for a connective of two operands.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_binary(uint32_t id, const expr* left,
                                                                        const expr* right) {
    const expr* one = make_literal_.make_literal(integer(1));
    const expr* zero = make_literal_.make_literal(integer(0));
    const expr* left_negated = find_negated(left);
    const expr* right_negated = find_negated(right);
    const bool complementary = left_negated == right || right_negated == left;
    if (id == symbols_.conjunction) {
        if (left == right)
            return left;
        if (complementary)
            return zero;
        if (left_negated != nullptr && right_negated != nullptr)
            return make_connective(symbols_.joint_denial, {left_negated, right_negated});
        const bool absorbs = is_functor(right, symbols_.disjunction, 2)
                             && (std::get<expr::functor>(right->content).args[0] == left
                                 || std::get<expr::functor>(right->content).args[1] == left);
        if (absorbs)
            return left;
        return nullptr;
    }
    if (id == symbols_.disjunction) {
        if (left == right)
            return left;
        if (complementary)
            return one;
        if (left_negated != nullptr && right_negated != nullptr)
            return make_connective(symbols_.alternative_denial, {left_negated, right_negated});
        if (left_negated != nullptr)
            return make_connective(symbols_.implication, {left_negated, right});
        const bool absorbs = is_functor(right, symbols_.conjunction, 2)
                             && (std::get<expr::functor>(right->content).args[0] == left
                                 || std::get<expr::functor>(right->content).args[1] == left);
        if (absorbs)
            return left;
        return simplify_expansion(left, right);
    }
    if (id == symbols_.exclusion || id == symbols_.equivalence) {
        const bool exclusion = id == symbols_.exclusion;
        if (left == right)
            return exclusion ? zero : one;
        if (complementary)
            return exclusion ? one : zero;
        if (left_negated != nullptr && right_negated != nullptr)
            return make_connective(id, {left_negated, right_negated});
        if (left_negated != nullptr)
            return make_connective(exclusion ? symbols_.equivalence : symbols_.exclusion, {left_negated, right});
        return nullptr;
    }
    if (id == symbols_.implication) {
        if (left == right)
            return one;
        if (left_negated == right)
            return right;
        return nullptr;
    }
    if (id == symbols_.alternative_denial || id == symbols_.joint_denial) {
        if (left == right)
            return negate(left);
        if (complementary)
            return id == symbols_.alternative_denial ? one : zero;
        return nullptr;
    }
    return nullptr;
}

// The expansions of xor, xnor, mux and maj, or(left, right) for two `and`s.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_expansion(const expr* left, const expr* right) {
    if (!is_functor(left, symbols_.conjunction, 2) || !is_functor(right, symbols_.conjunction, 2))
        return nullptr;
    const expr::functor& left_conjunction = std::get<expr::functor>(left->content);
    const expr::functor& right_conjunction = std::get<expr::functor>(right->content);
    for (size_t swap = 0; swap < 2; ++swap) {
        // left is and(pivot, partner)
        const expr* pivot = left_conjunction.args[swap];
        const expr* partner = left_conjunction.args[1 - swap];
        const expr* partner_negated = find_negated(partner);
        for (size_t order = 0; order < 2; ++order) {
            const expr* first = right_conjunction.args[order];
            const expr* second = right_conjunction.args[1 - order];
            if (partner_negated != nullptr && find_negated(first) == pivot && second == partner_negated)
                return make_connective(symbols_.exclusion, {pivot, partner_negated});
            const expr* first_negated = find_negated(first);
            const expr* second_negated = find_negated(second);
            if (first_negated == pivot && second_negated == partner)
                return make_connective(symbols_.equivalence, {pivot, partner});
            // or(and(s, x), and(not(s), y))
            if (first_negated == pivot)
                return make_connective(symbols_.multiplexer, {pivot, partner, second});
            // or(and(a, or(b, c)), and(b, c))
            const bool spans = is_functor(partner, symbols_.disjunction, 2);
            if (!spans)
                continue;
            const expr::functor& span = std::get<expr::functor>(partner->content);
            const bool same = (span.args[0] == first && span.args[1] == second)
                              || (span.args[0] == second && span.args[1] == first);
            if (same)
                return make_connective(symbols_.majority, {pivot, first, second});
        }
    }
    return nullptr;
}

// A nest of xors with two equal operands, those two cancelled; nothing when no two are equal.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::simplify_chain(const expr* e) {
    std::vector<const expr*> operands;
    collect_chain(e, operands);
    std::map<const expr*, size_t> counts;
    for (const expr* operand : operands)
        ++counts[operand];
    bool cancels = false;
    for (const auto& [operand, count] : counts)
        cancels = cancels || count >= 2;
    if (!cancels)
        return nullptr;
    const expr* chain = nullptr;
    for (const expr* operand : operands) {
        const size_t count = counts[operand];
        const bool cancelled = count % 2 == 0;
        if (cancelled)
            continue;
        counts[operand] = 0;
        chain = chain == nullptr ? operand : make_connective(symbols_.exclusion, {chain, operand});
    }
    return chain == nullptr ? make_literal_.make_literal(integer(0)) : chain;
}

LOGIC_SIMPLIFIER_TEMPLATE void LOGIC_SIMPLIFIER::collect_chain(const expr* e,
                                                               std::vector<const expr*>& operands) const {
    if (!is_functor(e, symbols_.exclusion, 2)) {
        operands.push_back(e);
        return;
    }
    const expr::functor& functor = std::get<expr::functor>(e->content);
    collect_chain(functor.args[0], operands);
    collect_chain(functor.args[1], operands);
}

LOGIC_SIMPLIFIER_TEMPLATE std::optional<bool> LOGIC_SIMPLIFIER::find_truth(const expr* e) const {
    const std::optional<integer> value = find_literal_value_.find_value(e);
    const bool truth_value = value.has_value() && (value.value() == 0 || value.value() == 1);
    if (!truth_value)
        return std::nullopt;
    return value.value() == 1;
}

// a, for e = not(a); else nullptr.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::find_negated(const expr* e) const {
    if (!is_functor(e, symbols_.negation, 1))
        return nullptr;
    return std::get<expr::functor>(e->content).args[0];
}

// A formula no larger than e meaning not(e): a for e = not(a), a binary connective's opposite (and and nand, or and
// nor, xor and xnor), the other constant; else nullptr.
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::find_complement(const expr* e) {
    const expr* inner = find_negated(e);
    if (inner != nullptr)
        return inner;
    const std::optional<bool> truth = find_truth(e);
    if (truth.has_value())
        return make_literal_.make_literal(integer(truth.value() ? 0 : 1));
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.size() != 2)
        return nullptr;
    const std::map<uint32_t, uint32_t> opposite{{symbols_.conjunction, symbols_.alternative_denial},
                                                {symbols_.alternative_denial, symbols_.conjunction},
                                                {symbols_.disjunction, symbols_.joint_denial},
                                                {symbols_.joint_denial, symbols_.disjunction},
                                                {symbols_.exclusion, symbols_.equivalence},
                                                {symbols_.equivalence, symbols_.exclusion}};
    const auto flipped = opposite.find(functor->id);
    if (flipped == opposite.end())
        return nullptr;
    return make_connective(flipped->second, functor->args);
}

LOGIC_SIMPLIFIER_TEMPLATE bool LOGIC_SIMPLIFIER::is_functor(const expr* e, uint32_t id, size_t arity) const {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    return functor != nullptr && functor->id == id && functor->args.size() == arity;
}

LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::make_connective(uint32_t id, std::vector<const expr*> args) {
    return make_functor_.make_functor(id, args);
}

// not(e), or a for e = not(a).
LOGIC_SIMPLIFIER_TEMPLATE const expr* LOGIC_SIMPLIFIER::negate(const expr* e) {
    const expr* inner = find_negated(e);
    return inner != nullptr ? inner : make_connective(symbols_.negation, {e});
}

#undef LOGIC_SIMPLIFIER
#undef LOGIC_SIMPLIFIER_TEMPLATE

#endif
