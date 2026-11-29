#ifndef LIST_EVALUATOR_HPP
#define LIST_EVALUATOR_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/list_symbols.hpp"

// The value of a list program at a list it is applied to, as an interned value: a list (`cons`/`nil` chain) or an
// element. `#0` is that list; literals and `nil` are themselves; `cons` builds a list from the values of its arguments;
// `map`, `filter` and `fold` run over the value of their list argument, unwrapping their functions' binders (one for
// map and filter, two for fold, as `lam`s or a `lams`) and handing the bodies to the element domain at `point(element)`
// for map and filter and `point(head, accumulator)` for fold, which binds `#0` and `#1` in that order. A fold step the
// element domain cannot evaluate, such as one building a list (`append(#1, cons(#0, nil))`), is evaluated here instead,
// with the head and the accumulator substituted for `#0` and `#1` (a nested binder is not entered: its indices are its
// own). `append` joins the values of two lists, and `reverse` reverses one. Also decides `lt(a, b)` between two values
// that are literals, for regions over lists. No value for anything else, or where the element domain has none.
template<typename IFindElements,
         typename IMakeList,
         typename IMakeFunctor,
         typename IFindLiteralValue,
         typename IEvaluateElementAt,
         typename IEvaluateConditionAtElement,
         typename IEvaluateStepAt,
         typename IFindBody,
         typename ICountBinders>
struct list_evaluator {
    list_evaluator(IFindElements& find_elements,
                   IMakeList& make_list,
                   IMakeFunctor& make_functor,
                   IFindLiteralValue& find_literal_value,
                   IEvaluateElementAt& evaluate_element_at,
                   IEvaluateConditionAtElement& evaluate_condition_at_element,
                   IEvaluateStepAt& evaluate_step_at,
                   IFindBody& find_body,
                   ICountBinders& count_binders,
                   list_symbols symbols,
                   uint32_t point_symbol,
                   uint32_t less_symbol);
    std::optional<const expr*> evaluate_at(const expr* e, const expr* input);
    std::optional<bool> evaluate_condition_at(const expr* condition, const expr* input);
private:
    std::optional<const expr*> evaluate_map(const expr* body, const std::vector<const expr*>& elements);
    std::optional<const expr*> evaluate_filter(const expr* condition, const std::vector<const expr*>& elements);
    std::optional<const expr*> evaluate_fold(const expr* step, const expr* base,
                                             const std::vector<const expr*>& elements, const expr* input);
    const expr* substitute(const expr* body, const expr* head, const expr* accumulator);

    IFindElements& find_elements_;
    IMakeList& make_list_;
    IMakeFunctor& make_functor_;
    IFindLiteralValue& find_literal_value_;
    IEvaluateElementAt& evaluate_element_at_;
    IEvaluateConditionAtElement& evaluate_condition_at_element_;
    IEvaluateStepAt& evaluate_step_at_;
    IFindBody& find_body_;
    ICountBinders& count_binders_;
    list_symbols symbols_;
    uint32_t point_symbol_;
    uint32_t less_symbol_;
};

#define LIST_EVALUATOR_TEMPLATE                                                                               \
    template<typename IFindElements, typename IMakeList, typename IMakeFunctor, typename IFindLiteralValue, \
             typename IEvaluateElementAt, typename IEvaluateConditionAtElement, typename IEvaluateStepAt, typename IFindBody, \
             typename ICountBinders>
#define LIST_EVALUATOR                                                                                       \
    list_evaluator<IFindElements, IMakeList, IMakeFunctor, IFindLiteralValue, IEvaluateElementAt, IEvaluateConditionAtElement, \
                   IEvaluateStepAt, IFindBody, ICountBinders>

LIST_EVALUATOR_TEMPLATE LIST_EVALUATOR::list_evaluator(
    IFindElements& find_elements,
    IMakeList& make_list,
    IMakeFunctor& make_functor,
    IFindLiteralValue& find_literal_value,
    IEvaluateElementAt& evaluate_element_at,
    IEvaluateConditionAtElement& evaluate_condition_at_element,
    IEvaluateStepAt& evaluate_step_at,
    IFindBody& find_body,
    ICountBinders& count_binders,
    list_symbols symbols,
    uint32_t point_symbol,
    uint32_t less_symbol)
    : find_elements_(find_elements)
    , make_list_(make_list)
    , make_functor_(make_functor)
    , find_literal_value_(find_literal_value)
    , evaluate_element_at_(evaluate_element_at)
    , evaluate_condition_at_element_(evaluate_condition_at_element)
    , evaluate_step_at_(evaluate_step_at)
    , find_body_(find_body)
    , count_binders_(count_binders)
    , symbols_(symbols)
    , point_symbol_(point_symbol)
    , less_symbol_(less_symbol) {}

LIST_EVALUATOR_TEMPLATE std::optional<const expr*> LIST_EVALUATOR::evaluate_at(const expr* e, const expr* input) {
    const expr::functor* f = std::get_if<expr::functor>(&e->content);
    if (f == nullptr)
        return std::nullopt;
    if (f->args.empty()) {
        if (f->id == symbols_.input)
            return input;
        const bool constant = f->id == symbols_.nil || find_literal_value_.find_value(e).has_value();
        if (!constant)
            return std::nullopt;
        return e;
    }
    if (f->id == symbols_.cons && f->args.size() == 2) {
        const std::optional<const expr*> head = evaluate_at(f->args[0], input);
        if (!head.has_value())
            return std::nullopt;
        const std::optional<const expr*> tail = evaluate_at(f->args[1], input);
        if (!tail.has_value())
            return std::nullopt;
        return make_functor_.make_functor(symbols_.cons, {head.value(), tail.value()});
    }
    if (f->id == symbols_.reverse && f->args.size() == 1) {
        const std::optional<const expr*> list = evaluate_at(f->args[0], input);
        if (!list.has_value())
            return std::nullopt;
        std::optional<std::vector<const expr*>> elements = find_elements_.find_elements(list.value());
        if (!elements.has_value())
            return std::nullopt;
        std::reverse(elements.value().begin(), elements.value().end());
        return make_list_.make_list(elements.value());
    }
    if (f->id == symbols_.append && f->args.size() == 2) {
        const std::optional<const expr*> first = evaluate_at(f->args[0], input);
        if (!first.has_value())
            return std::nullopt;
        const std::optional<const expr*> second = evaluate_at(f->args[1], input);
        if (!second.has_value())
            return std::nullopt;
        std::optional<std::vector<const expr*>> joined = find_elements_.find_elements(first.value());
        const std::optional<std::vector<const expr*>> rest = find_elements_.find_elements(second.value());
        if (!joined.has_value() || !rest.has_value())
            return std::nullopt;
        joined.value().insert(joined.value().end(), rest.value().begin(), rest.value().end());
        return make_list_.make_list(joined.value());
    }
    const bool program = (f->id == symbols_.map && f->args.size() == 2)
                         || (f->id == symbols_.filter && f->args.size() == 2)
                         || (f->id == symbols_.fold && f->args.size() == 3);
    if (!program)
        return std::nullopt;
    // the body under the function's binders: one for map and filter, two for fold
    const std::optional<const expr*> function_body = find_body_.find_body(f->args[0], f->id == symbols_.fold ? 2 : 1);
    if (!function_body.has_value())
        return std::nullopt;
    const expr* body = function_body.value();
    const std::optional<const expr*> list = evaluate_at(f->args.back(), input);
    if (!list.has_value())
        return std::nullopt;
    const std::optional<std::vector<const expr*>> elements = find_elements_.find_elements(list.value());
    if (!elements.has_value())
        return std::nullopt;
    if (f->id == symbols_.map)
        return evaluate_map(body, elements.value());
    if (f->id == symbols_.filter)
        return evaluate_filter(body, elements.value());
    const std::optional<const expr*> base = evaluate_at(f->args[1], input);
    if (!base.has_value())
        return std::nullopt;
    return evaluate_fold(body, base.value(), elements.value(), input);
}

LIST_EVALUATOR_TEMPLATE std::optional<bool> LIST_EVALUATOR::evaluate_condition_at(const expr* condition, const expr* input) {
    const expr::functor* f = std::get_if<expr::functor>(&condition->content);
    if (f == nullptr || f->id != less_symbol_ || f->args.size() != 2)
        return std::nullopt;
    const std::optional<const expr*> left = evaluate_at(f->args[0], input);
    if (!left.has_value())
        return std::nullopt;
    const std::optional<const expr*> right = evaluate_at(f->args[1], input);
    if (!right.has_value())
        return std::nullopt;
    const std::optional<integer> left_value = find_literal_value_.find_value(left.value());
    const std::optional<integer> right_value = find_literal_value_.find_value(right.value());
    if (!left_value.has_value() || !right_value.has_value())
        return std::nullopt;
    return left_value.value() < right_value.value();
}

LIST_EVALUATOR_TEMPLATE std::optional<const expr*> LIST_EVALUATOR::evaluate_map(
    const expr* body, const std::vector<const expr*>& elements) {
    std::vector<const expr*> mapped;
    mapped.reserve(elements.size());
    for (const expr* element : elements) {
        const std::optional<const expr*> value =
            evaluate_element_at_.evaluate_at(body, make_functor_.make_functor(point_symbol_, {element}));
        if (!value.has_value())
            return std::nullopt;
        mapped.push_back(value.value());
    }
    return make_list_.make_list(mapped);
}

LIST_EVALUATOR_TEMPLATE std::optional<const expr*> LIST_EVALUATOR::evaluate_filter(
    const expr* condition, const std::vector<const expr*>& elements) {
    std::vector<const expr*> kept;
    for (const expr* element : elements) {
        const std::optional<bool> holds =
            evaluate_condition_at_element_.evaluate_condition_at(condition, make_functor_.make_functor(point_symbol_, {element}));
        if (!holds.has_value())
            return std::nullopt;
        if (!holds.value())
            continue;
        kept.push_back(element);
    }
    return make_list_.make_list(kept);
}

LIST_EVALUATOR_TEMPLATE std::optional<const expr*> LIST_EVALUATOR::evaluate_fold(
    const expr* step, const expr* base, const std::vector<const expr*>& elements, const expr* input) {
    const expr* accumulated = base;
    for (auto element = elements.rbegin(); element != elements.rend(); ++element) {
        std::optional<const expr*> value =
            evaluate_step_at_.evaluate_at(step, make_functor_.make_functor(point_symbol_, {*element, accumulated}));
        if (!value.has_value())
            value = evaluate_at(substitute(step, *element, accumulated), input);
        if (!value.has_value())
            return std::nullopt;
        accumulated = value.value();
    }
    return accumulated;
}

// The body with the head for `#0` and the accumulator for `#1`, outside any nested binder.
LIST_EVALUATOR_TEMPLATE const expr* LIST_EVALUATOR::substitute(
    const expr* body, const expr* head, const expr* accumulator) {
    const expr::functor* f = std::get_if<expr::functor>(&body->content);
    if (f == nullptr || count_binders_.count_binders(body) > 0)
        return body;
    if (f->args.empty() && f->id == symbols_.head)
        return head;
    if (f->args.empty() && f->id == symbols_.accumulator)
        return accumulator;
    std::vector<const expr*> args;
    args.reserve(f->args.size());
    for (const expr* arg : f->args)
        args.push_back(substitute(arg, head, accumulator));
    return make_functor_.make_functor(f->id, args);
}

#undef LIST_EVALUATOR
#undef LIST_EVALUATOR_TEMPLATE

#endif
