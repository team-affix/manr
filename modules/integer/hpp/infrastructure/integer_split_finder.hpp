#ifndef INTEGER_SPLIT_FINDER_HPP
#define INTEGER_SPLIT_FINDER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <set>
#include <iterator>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The largest enumerated term thresholded, unless the caller says otherwise.
inline constexpr size_t k_integer_default_max_threshold_size = 3;

// Finds the threshold conditions over small enumerated integer terms (the inputs, x·y, x − y, …): less(t, a + 1),
// that is t ≤ a, for every value a the term takes on the rows but its greatest, so every way a threshold on it splits
// the rows is found once. The constants come from the data, on the side of the values seen below the threshold.
template<typename IMakeLiteral>
struct integer_split_finder {
    integer_split_finder(IMakeLiteral& make_literal, const type* integer_type,
                         std::shared_ptr<const function_definition> less,
                         size_t max_threshold_size = k_integer_default_max_threshold_size);
    std::vector<default_banked_term> find_splits(const std::vector<default_banked_term>& bank) const;
private:
    IMakeLiteral& make_literal_;
    const type* integer_type_;
    std::shared_ptr<const function_definition> less_;
    size_t max_threshold_size_;
};

#define INTEGER_SPLIT_FINDER_TEMPLATE template<typename IMakeLiteral>
#define INTEGER_SPLIT_FINDER integer_split_finder<IMakeLiteral>

INTEGER_SPLIT_FINDER_TEMPLATE
INTEGER_SPLIT_FINDER::integer_split_finder(IMakeLiteral& make_literal, const type* integer_type,
                                           std::shared_ptr<const function_definition> less,
                                           size_t max_threshold_size)
    : make_literal_(make_literal)
    , integer_type_(integer_type)
    , less_(std::move(less))
    , max_threshold_size_(max_threshold_size) {}

INTEGER_SPLIT_FINDER_TEMPLATE
std::vector<default_banked_term> INTEGER_SPLIT_FINDER::find_splits(const std::vector<default_banked_term>& bank) const {
    const type* const condition_type = std::get<function_signature>(less_->function_type->content).return_type;
    std::vector<default_banked_term> splits;
    for (const default_banked_term& operand : bank) {
        if (operand.size > max_threshold_size_) break;
        if (operand.value_type != integer_type_) continue;
        std::set<integer> distinct;
        for (const std::any& value : operand.values)
            distinct.insert(std::any_cast<const integer&>(value));
        for (auto below = distinct.begin(); std::next(below) != distinct.end(); ++below) {
            const integer threshold = *below + 1;
            std::vector<std::any> values;
            for (const std::any& value : operand.values)
                values.push_back(std::any(std::any_cast<const integer&>(value) < threshold));
            term literal{.content = term::call{
                             .definition = make_literal_.make_literal(integer_type_, std::any(threshold)),
                             .children = {}}};
            term built{.content = term::call{.definition = less_, .children = {operand.built, std::move(literal)}}};
            splits.push_back(default_banked_term{.built = std::move(built),
                                         .value_type = condition_type,
                                         .values = std::move(values),
                                         .size = operand.size + 2});
        }
    }
    return splits;
}

#undef INTEGER_SPLIT_FINDER_TEMPLATE
#undef INTEGER_SPLIT_FINDER

#endif
