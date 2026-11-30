#ifndef PROG_RELATION_MATCHER_HPP
#define PROG_RELATION_MATCHER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_spec.hpp"

// Whether a value meets a wanted output under a relation (`prog_spec`): equal; a permutation of its elements; the
// same set of elements; nonzero exactly where the wanted is (a predicate); holding the wanted as a subsequence.
// Values are interned, so elements compare by pointer.
template<typename IFindLiteralValue, typename IFindElements>
struct prog_relation_matcher {
    prog_relation_matcher(IFindLiteralValue& find_literal_value, IFindElements& find_elements);
    bool match(uint8_t relation, const expr* value, const expr* wanted) const;
private:
    static bool holds_subsequence(const std::vector<const expr*>& values, const std::vector<const expr*>& wanted);

    IFindLiteralValue& find_literal_value_;
    IFindElements& find_elements_;
};

#define PROG_RELATION_MATCHER_TEMPLATE template<typename IFindLiteralValue, typename IFindElements>
#define PROG_RELATION_MATCHER          prog_relation_matcher<IFindLiteralValue, IFindElements>

PROG_RELATION_MATCHER_TEMPLATE PROG_RELATION_MATCHER::prog_relation_matcher(IFindLiteralValue& find_literal_value,
                                                                            IFindElements& find_elements)
    : find_literal_value_(find_literal_value)
    , find_elements_(find_elements) {}

PROG_RELATION_MATCHER_TEMPLATE bool PROG_RELATION_MATCHER::match(uint8_t relation, const expr* value,
                                                                 const expr* wanted) const {
    if (relation == k_prog_relation_equal)
        return value == wanted;
    if (relation == k_prog_relation_truth) {
        const std::optional<integer> got = find_literal_value_.find_value(value);
        const std::optional<integer> truth = find_literal_value_.find_value(wanted);
        return got.has_value() && truth.has_value() && (got.value() != 0) == (truth.value() != 0);
    }
    const std::optional<std::vector<const expr*>> got = find_elements_.find_elements(value);
    const std::optional<std::vector<const expr*>> want = find_elements_.find_elements(wanted);
    if (!got.has_value() || !want.has_value())
        return false;
    std::vector<const expr*> left = got.value();
    std::vector<const expr*> right = want.value();
    if (relation == k_prog_relation_supersequence)
        return holds_subsequence(left, right);
    std::sort(left.begin(), left.end());
    std::sort(right.begin(), right.end());
    if (relation == k_prog_relation_set) {
        left.erase(std::unique(left.begin(), left.end()), left.end());
        right.erase(std::unique(right.begin(), right.end()), right.end());
    }
    return left == right;
}

// whether the values hold the wanted ones in order, maybe with others between
PROG_RELATION_MATCHER_TEMPLATE bool PROG_RELATION_MATCHER::holds_subsequence(const std::vector<const expr*>& values,
                                                                             const std::vector<const expr*>& wanted) {
    size_t matched = 0;
    for (const expr* element : values) {
        const bool next = matched < wanted.size() && wanted[matched] == element;
        if (next)
            ++matched;
    }
    return matched == wanted.size();
}

#undef PROG_RELATION_MATCHER
#undef PROG_RELATION_MATCHER_TEMPLATE

#endif
