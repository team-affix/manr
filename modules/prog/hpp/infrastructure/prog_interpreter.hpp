#ifndef PROG_INTERPRETER_HPP
#define PROG_INTERPRETER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <set>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_symbols.hpp"
#include "value_objects/prog_value.hpp"

constexpr size_t k_prog_default_max_steps = 200000;

// Runs a program of `prog_symbols` on data of any shape. Values are interned expressions (literals, lists, trees, any
// other constructor as a record, a tuple `point(...)`) or closures; indices `#k` read an environment, `#0` the
// innermost binding. `interpret(e, env, arguments)` is the data value of e with the env's values for its indices (the
// innermost, `#0`, last); with arguments, a function value of as many parameters is applied to them (the first
// `#(k-1)`, the last `#0`), and a data value is the value whatever the arguments. Arithmetic on a value that is not a
// literal (one holding a hole `?k`) is kept symbolic (`add(?1, 1)`), so the piecewise hole matcher can solve it; a
// comparison or a structural step on one has no value. No value either for an unknown shape, a failed step (the head
// of an empty list), a function value without arguments to take, or a run past `max_steps`.
template<typename IFindIndex, typename IFindLiteralValue, typename IMakeLiteral, typename IMakeFunctor,
         typename IFindElements, typename IMakeList, typename IFindHole>
struct prog_interpreter {
    prog_interpreter(IFindIndex& find_index,
                     IFindLiteralValue& find_literal_value,
                     IMakeLiteral& make_literal,
                     IMakeFunctor& make_functor,
                     IFindElements& find_elements,
                     IMakeList& make_list,
                     IFindHole& find_hole,
                     prog_symbols symbols,
                     size_t max_steps = k_prog_default_max_steps);
    std::optional<const expr*> interpret(const expr* e, const std::vector<const expr*>& env,
                                         const std::vector<const expr*>& arguments);
private:
    using env_t = std::shared_ptr<const prog_frame>;
    using values_t = std::vector<const expr*>;

    static constexpr size_t k_max_lams_arity = 8;
    static constexpr size_t k_max_exponent = 64;

    std::optional<prog_value> evaluate(const expr* e, const env_t& env, size_t& steps);
    std::optional<const expr*> evaluate_data(const expr* e, const env_t& env, size_t& steps);
    static std::optional<prog_value> find_binding(const env_t& env, size_t index);
    std::optional<prog_value> evaluate_application(const expr::functor& functor, const env_t& env, size_t& steps);
    std::optional<prog_value> evaluate_piecewise(const expr::functor& functor, const env_t& env, size_t& steps);
    std::optional<prog_value> evaluate_higher_order(const expr::functor& functor, const env_t& env, size_t& steps);
    std::optional<prog_value> evaluate_zip_with(const prog_value& function, const values_t& data, size_t& steps);
    std::optional<const expr*> evaluate_operation(const expr::functor& functor, const env_t& env, size_t& steps);
    std::optional<const expr*> evaluate_number_operation(uint32_t symbol, const values_t& args);
    std::optional<const expr*> evaluate_list_operation(uint32_t symbol, const values_t& args);
    static values_t collect_distinct(const values_t& elements);
    std::optional<const expr*> evaluate_record_operation(const values_t& args);
    std::optional<const expr*> evaluate_graph_operation(const values_t& args);
    std::optional<prog_value> apply(const prog_value& function, const values_t& args, size_t& steps);
    std::optional<const expr*> apply_data(const prog_value& function, const values_t& args, size_t& steps);
    std::optional<const expr*> fold_tree(const prog_value& function, const expr* base, const expr* tree, size_t& steps);
    const expr* make_truth(bool truth);
    bool holds_hole(const expr* e) const;
    static prog_value make_data(const expr* data);
    static env_t push(const env_t& env, const prog_value& value);

    IFindIndex& find_index_;
    IFindLiteralValue& find_literal_value_;
    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    IFindElements& find_elements_;
    IMakeList& make_list_;
    IFindHole& find_hole_;
    prog_symbols symbols_;
    size_t max_steps_;
};

#define PROG_INTERPRETER_TEMPLATE                                                                         \
    template<typename IFindIndex, typename IFindLiteralValue, typename IMakeLiteral, typename IMakeFunctor, \
             typename IFindElements, typename IMakeList, typename IFindHole>
#define PROG_INTERPRETER                                                                                 \
    prog_interpreter<IFindIndex, IFindLiteralValue, IMakeLiteral, IMakeFunctor, IFindElements, IMakeList, \
                     IFindHole>

PROG_INTERPRETER_TEMPLATE PROG_INTERPRETER::prog_interpreter(IFindIndex& find_index,
                                                             IFindLiteralValue& find_literal_value,
                                                             IMakeLiteral& make_literal,
                                                             IMakeFunctor& make_functor,
                                                             IFindElements& find_elements,
                                                             IMakeList& make_list,
                                                             IFindHole& find_hole,
                                                             prog_symbols symbols,
                                                             size_t max_steps)
    : find_index_(find_index)
    , find_literal_value_(find_literal_value)
    , make_literal_(make_literal)
    , make_functor_(make_functor)
    , find_elements_(find_elements)
    , make_list_(make_list)
    , find_hole_(find_hole)
    , symbols_(symbols)
    , max_steps_(max_steps) {}

PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::interpret(
    const expr* e, const std::vector<const expr*>& env, const std::vector<const expr*>& arguments) {
    size_t steps = max_steps_;
    env_t bound;
    for (const expr* value : env)
        bound = push(bound, make_data(value));
    const std::optional<prog_value> value = evaluate(e, bound, steps);
    if (!value.has_value())
        return std::nullopt;
    if (value.value().data != nullptr)
        return value.value().data;
    if (arguments.empty() || value.value().arity != arguments.size())
        return std::nullopt;
    return apply_data(value.value(), arguments, steps);
}

PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::evaluate(const expr* e, const env_t& env,
                                                                               size_t& steps) {
    if (steps == 0)
        return std::nullopt;
    --steps;
    if (std::holds_alternative<expr::var>(e->content))
        return make_data(e);
    const expr::functor& functor = std::get<expr::functor>(e->content);
    const std::optional<size_t> index = find_index_.find_index(e);
    if (index.has_value())
        return find_binding(env, index.value());
    if (functor.args.empty())
        return make_data(e);
    if (functor.id == symbols_.lambda && functor.args.size() == 1)
        return prog_value{.data = nullptr, .body = functor.args[0], .arity = 1, .captured = env};
    if (functor.id == symbols_.lambdas && functor.args.size() == 2) {
        const std::optional<integer> count = find_literal_value_.find_value(functor.args[0]);
        const bool valid_arity = count.has_value() && count.value() >= 1 && count.value() <= k_max_lams_arity;
        if (!valid_arity)
            return std::nullopt;
        return prog_value{.data = nullptr, .body = functor.args[1], .arity = static_cast<size_t>(count.value()),
                          .captured = env};
    }
    if (functor.id == symbols_.application && functor.args.size() >= 2)
        return evaluate_application(functor, env, steps);
    if (functor.id == symbols_.binding && functor.args.size() == 2) {
        const std::optional<prog_value> bound = evaluate(functor.args[0], env, steps);
        if (!bound.has_value())
            return std::nullopt;
        return evaluate(functor.args[1], push(env, bound.value()), steps);
    }
    if (functor.id == symbols_.piecewise)
        return evaluate_piecewise(functor, env, steps);
    const bool higher_order = functor.id == symbols_.map || functor.id == symbols_.filter || functor.id == symbols_.fold
                              || functor.id == symbols_.scan || functor.id == symbols_.zip_with
                              || functor.id == symbols_.tree_fold;
    if (higher_order)
        return evaluate_higher_order(functor, env, steps);
    const std::optional<const expr*> operation = evaluate_operation(functor, env, steps);
    if (operation.has_value())
        return make_data(operation.value());
    return std::nullopt;
}

PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::evaluate_data(const expr* e, const env_t& env,
                                                                                    size_t& steps) {
    const std::optional<prog_value> value = evaluate(e, env, steps);
    if (!value.has_value() || value.value().data == nullptr)
        return std::nullopt;
    return value.value().data;
}

// the value bound `index` frames out (`#0` the innermost); none past the outermost
PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::find_binding(const env_t& env, size_t index) {
    env_t frame = env;
    for (size_t step = 0; step < index && frame != nullptr; ++step)
        frame = frame->next;
    if (frame == nullptr)
        return std::nullopt;
    return frame->value;
}

// app(f, a1, ..., ak): the function applied to the arguments' values
PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::evaluate_application(
    const expr::functor& functor, const env_t& env, size_t& steps) {
    const std::optional<prog_value> function = evaluate(functor.args[0], env, steps);
    if (!function.has_value())
        return std::nullopt;
    values_t args;
    for (size_t position = 1; position < functor.args.size(); ++position) {
        const std::optional<const expr*> arg = evaluate_data(functor.args[position], env, steps);
        if (!arg.has_value())
            return std::nullopt;
        args.push_back(arg.value());
    }
    return apply(function.value(), args, steps);
}

// pw(when(c, v), ..., d): the value of the first branch whose condition holds, else the default's
PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::evaluate_piecewise(
    const expr::functor& functor, const env_t& env, size_t& steps) {
    for (size_t position = 0; position + 1 < functor.args.size(); ++position) {
        const expr::functor* branch = std::get_if<expr::functor>(&functor.args[position]->content);
        const bool guarded = branch != nullptr && branch->id == symbols_.region && branch->args.size() == 2;
        if (!guarded)
            return std::nullopt;
        const std::optional<const expr*> truth = evaluate_data(branch->args[0], env, steps);
        const std::optional<integer> value =
            truth.has_value() ? find_literal_value_.find_value(truth.value()) : std::optional<integer>{};
        if (!value.has_value())
            return std::nullopt;
        if (value.value() != 0)
            return evaluate(branch->args[1], env, steps);
    }
    return evaluate(functor.args.back(), env, steps);
}

// map, filter, fold, scan, zipwith over lists and tfold over trees: a function and the data it runs over
PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::evaluate_higher_order(
    const expr::functor& functor, const env_t& env, size_t& steps) {
    const size_t arity = functor.id == symbols_.map || functor.id == symbols_.filter ? 2 : 3;
    if (functor.args.size() != arity)
        return std::nullopt;
    const std::optional<prog_value> function = evaluate(functor.args[0], env, steps);
    if (!function.has_value() || function.value().data != nullptr)
        return std::nullopt;
    values_t data;
    for (size_t position = 1; position < functor.args.size(); ++position) {
        const std::optional<const expr*> value = evaluate_data(functor.args[position], env, steps);
        if (!value.has_value())
            return std::nullopt;
        data.push_back(value.value());
    }
    if (functor.id == symbols_.tree_fold) {
        const std::optional<const expr*> folded = fold_tree(function.value(), data[0], data[1], steps);
        return folded.has_value() ? std::optional<prog_value>(make_data(folded.value())) : std::nullopt;
    }
    const std::optional<values_t> elements = find_elements_.find_elements(data.back());
    if (!elements.has_value())
        return std::nullopt;
    if (functor.id == symbols_.zip_with)
        return evaluate_zip_with(function.value(), data, steps);
    values_t result;
    const expr* running = functor.id == symbols_.fold || functor.id == symbols_.scan ? data[0] : nullptr;
    const bool right = functor.id == symbols_.fold;
    for (size_t position = 0; position < elements.value().size(); ++position) {
        const expr* element = elements.value()[right ? elements.value().size() - 1 - position : position];
        if (running != nullptr) {
            const std::optional<const expr*> value = apply_data(function.value(), {running, element}, steps);
            if (!value.has_value())
                return std::nullopt;
            running = value.value();
            if (functor.id == symbols_.scan)
                result.push_back(running);
            continue;
        }
        const std::optional<const expr*> value = apply_data(function.value(), {element}, steps);
        if (!value.has_value())
            return std::nullopt;
        if (functor.id == symbols_.map) {
            result.push_back(value.value());
            continue;
        }
        const std::optional<integer> kept = find_literal_value_.find_value(value.value());
        if (!kept.has_value())
            return std::nullopt;
        if (kept.value() != 0)
            result.push_back(element);
    }
    if (functor.id == symbols_.fold)
        return make_data(running);
    return make_data(make_list_.make_list(result));
}

// zipwith(f, xs, ys): f over the elements of xs and ys pairwise, as far as the shorter goes
PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::evaluate_zip_with(const prog_value& function,
                                                                                        const values_t& data,
                                                                                        size_t& steps) {
    const std::optional<values_t> others = find_elements_.find_elements(data[1]);
    const std::optional<values_t> firsts = find_elements_.find_elements(data[0]);
    if (!others.has_value() || !firsts.has_value())
        return std::nullopt;
    values_t result;
    const size_t pairs = std::min(firsts.value().size(), others.value().size());
    for (size_t position = 0; position < pairs; ++position) {
        const std::optional<const expr*> value =
            apply_data(function, {firsts.value()[position], others.value()[position]}, steps);
        if (!value.has_value())
            return std::nullopt;
        result.push_back(value.value());
    }
    return make_data(make_list_.make_list(result));
}

// a first-order operation on the values of its arguments, by vocabulary family: numbers (arithmetic, comparisons,
// connectives, equality), lists, records, graphs; any other constructor is data (a tree node, a record, a tuple)
PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::evaluate_operation(
    const expr::functor& functor, const env_t& env, size_t& steps) {
    values_t args;
    for (const expr* arg : functor.args) {
        const std::optional<const expr*> value = evaluate_data(arg, env, steps);
        if (!value.has_value())
            return std::nullopt;
        args.push_back(value.value());
    }
    const uint32_t symbol = functor.id;
    const bool number = symbol == symbols_.add || symbol == symbols_.sub || symbol == symbols_.mul
                        || symbol == symbols_.pow || symbol == symbols_.mod || symbol == symbols_.max
                        || symbol == symbols_.min || symbol == symbols_.less || symbol == symbols_.less_equal
                        || symbol == symbols_.conjunction || symbol == symbols_.disjunction
                        || symbol == symbols_.negation || symbol == symbols_.equal;
    if (number)
        return evaluate_number_operation(symbol, args);
    const bool list = symbol == symbols_.cons || symbol == symbols_.head || symbol == symbols_.tail
                      || symbol == symbols_.length || symbol == symbols_.reverse || symbol == symbols_.sort
                      || symbol == symbols_.unique || symbol == symbols_.append || symbol == symbols_.member;
    if (list)
        return evaluate_list_operation(symbol, args);
    if (symbol == symbols_.field)
        return evaluate_record_operation(args);
    if (symbol == symbols_.reachable)
        return evaluate_graph_operation(args);
    return make_functor_.make_functor(symbol, args);
}

// add, sub, mul, pow (kept symbolic over a hole), mod, max, min, lt, le, and, or, not, and eq (structural)
PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::evaluate_number_operation(uint32_t symbol,
                                                                                                const values_t& args) {
    std::vector<std::optional<integer>> numbers;
    bool literal = true;
    for (const expr* arg : args) {
        numbers.push_back(find_literal_value_.find_value(arg));
        literal = literal && numbers.back().has_value();
    }
    const bool binary = args.size() == 2;
    if (symbol == symbols_.negation) {
        if (args.size() != 1 || !literal)
            return std::nullopt;
        return make_truth(numbers[0].value() == 0);
    }
    if (!binary)
        return std::nullopt;
    if (symbol == symbols_.equal) {
        if (holds_hole(args[0]) || holds_hole(args[1]))
            return std::nullopt;
        return make_truth(args[0] == args[1]);
    }
    if (symbol == symbols_.pow) {
        const bool small =
            numbers[1].has_value() && numbers[1].value() >= 0 && numbers[1].value() <= k_max_exponent;
        if (small && holds_hole(args[0]))
            return make_functor_.make_functor(symbol, args);
        if (!literal || !small)
            return std::nullopt;
        return make_literal_.make_literal(
            boost::multiprecision::pow(numbers[0].value(), static_cast<unsigned>(numbers[1].value())));
    }
    const bool ring = symbol == symbols_.add || symbol == symbols_.sub || symbol == symbols_.mul;
    const bool symbolic = ring && !literal && (holds_hole(args[0]) || holds_hole(args[1]));
    if (symbolic)
        return make_functor_.make_functor(symbol, args);
    if (!literal)
        return std::nullopt;
    const integer left = numbers[0].value();
    const integer right = numbers[1].value();
    if (symbol == symbols_.add)
        return make_literal_.make_literal(integer(left + right));
    if (symbol == symbols_.sub)
        return make_literal_.make_literal(integer(left - right));
    if (symbol == symbols_.mul)
        return make_literal_.make_literal(integer(left * right));
    if (symbol == symbols_.mod) {
        if (right <= 0)
            return std::nullopt;
        return make_literal_.make_literal(integer(((left % right) + right) % right));
    }
    if (symbol == symbols_.max || symbol == symbols_.min)
        return make_literal_.make_literal((symbol == symbols_.max) == (left < right) ? right : left);
    if (symbol == symbols_.less)
        return make_truth(left < right);
    if (symbol == symbols_.less_equal)
        return make_truth(left <= right);
    if (symbol == symbols_.conjunction)
        return make_truth(left != 0 && right != 0);
    return make_truth(left != 0 || right != 0);
}

// cons, head, tail, length, reverse, sort, unique, append, and elem
PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::evaluate_list_operation(uint32_t symbol,
                                                                                              const values_t& args) {
    const bool binary = args.size() == 2;
    if (symbol == symbols_.cons) {
        if (!binary)
            return std::nullopt;
        return make_functor_.make_functor(symbol, args);
    }
    if (symbol == symbols_.append) {
        if (!binary)
            return std::nullopt;
        std::optional<values_t> first = find_elements_.find_elements(args[0]);
        const std::optional<values_t> second = find_elements_.find_elements(args[1]);
        if (!first.has_value() || !second.has_value())
            return std::nullopt;
        first.value().insert(first.value().end(), second.value().begin(), second.value().end());
        return make_list_.make_list(first.value());
    }
    if (symbol == symbols_.member) {
        if (!binary)
            return std::nullopt;
        const std::optional<values_t> elements = find_elements_.find_elements(args[1]);
        if (!elements.has_value() || holds_hole(args[0]))
            return std::nullopt;
        return make_truth(std::find(elements.value().begin(), elements.value().end(), args[0])
                          != elements.value().end());
    }
    if (args.size() != 1)
        return std::nullopt;
    std::optional<values_t> elements = find_elements_.find_elements(args[0]);
    if (!elements.has_value())
        return std::nullopt;
    if (symbol == symbols_.length)
        return make_literal_.make_literal(integer(elements.value().size()));
    if ((symbol == symbols_.head || symbol == symbols_.tail) && elements.value().empty())
        return std::nullopt;
    if (symbol == symbols_.head)
        return elements.value().front();
    if (symbol == symbols_.tail)
        return make_list_.make_list(values_t(elements.value().begin() + 1, elements.value().end()));
    if (symbol == symbols_.reverse) {
        std::reverse(elements.value().begin(), elements.value().end());
        return make_list_.make_list(elements.value());
    }
    if (symbol == symbols_.unique)
        return make_list_.make_list(collect_distinct(elements.value()));
    std::vector<integer> sorted;
    for (const expr* element : elements.value()) {
        const std::optional<integer> value = find_literal_value_.find_value(element);
        if (!value.has_value())
            return std::nullopt;
        sorted.push_back(value.value());
    }
    std::sort(sorted.begin(), sorted.end());
    values_t made;
    for (const integer& value : sorted)
        made.push_back(make_literal_.make_literal(value));
    return make_list_.make_list(made);
}

// the first occurrence of each element, in order
PROG_INTERPRETER_TEMPLATE typename PROG_INTERPRETER::values_t PROG_INTERPRETER::collect_distinct(
    const values_t& elements) {
    values_t firsts;
    for (const expr* element : elements) {
        const bool seen = std::find(firsts.begin(), firsts.end(), element) != firsts.end();
        if (!seen)
            firsts.push_back(element);
    }
    return firsts;
}

// field(i, r): the i-th argument of the record r
PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::evaluate_record_operation(
    const values_t& args) {
    if (args.size() != 2)
        return std::nullopt;
    const std::optional<integer> position = find_literal_value_.find_value(args[0]);
    const expr::functor* record = std::get_if<expr::functor>(&args[1]->content);
    const bool readable = position.has_value() && record != nullptr && position.value() >= 0
                          && position.value() < integer(record->args.size());
    if (!readable)
        return std::nullopt;
    return record->args[static_cast<size_t>(position.value())];
}

// reachable(g, s): the sorted nodes reached from s over the edges of g, a list of two-field records
PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::evaluate_graph_operation(const values_t& args) {
    if (args.size() != 2)
        return std::nullopt;
    const std::optional<values_t> edges = find_elements_.find_elements(args[0]);
    if (!edges.has_value())
        return std::nullopt;
    std::vector<std::pair<const expr*, const expr*>> pairs;
    for (const expr* edge : edges.value()) {
        const expr::functor* fields = std::get_if<expr::functor>(&edge->content);
        if (fields == nullptr || fields->args.size() != 2)
            return std::nullopt;
        pairs.emplace_back(fields->args[0], fields->args[1]);
    }
    std::set<const expr*> seen{args[1]};
    std::deque<const expr*> frontier{args[1]};
    while (!frontier.empty()) {
        const expr* at = frontier.front();
        frontier.pop_front();
        for (const auto& [from, to] : pairs) {
            if (from != at || seen.contains(to))
                continue;
            seen.insert(to);
            frontier.push_back(to);
        }
    }
    std::vector<integer> reached;
    for (const expr* node : seen) {
        const std::optional<integer> value = find_literal_value_.find_value(node);
        if (!value.has_value())
            return std::nullopt;
        reached.push_back(value.value());
    }
    std::sort(reached.begin(), reached.end());
    values_t made;
    for (const integer& value : reached)
        made.push_back(make_literal_.make_literal(value));
    return make_list_.make_list(made);
}

PROG_INTERPRETER_TEMPLATE std::optional<prog_value> PROG_INTERPRETER::apply(const prog_value& function,
                                                                            const values_t& args, size_t& steps) {
    // curried: a closure of fewer parameters takes its share, and its value takes the rest
    prog_value current = function;
    size_t taken = 0;
    while (true) {
        const bool takes_share = current.data == nullptr && current.arity <= args.size() - taken;
        if (!takes_share)
            return std::nullopt;
        env_t env = current.captured;
        for (size_t parameter = 0; parameter < current.arity; ++parameter)
            env = push(env, make_data(args[taken + parameter]));
        taken += current.arity;
        const std::optional<prog_value> value = evaluate(current.body, env, steps);
        if (!value.has_value() || taken == args.size())
            return value;
        current = value.value();
    }
}

PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::apply_data(const prog_value& function,
                                                                                 const values_t& args, size_t& steps) {
    const std::optional<prog_value> value = apply(function, args, steps);
    if (!value.has_value() || value.value().data == nullptr)
        return std::nullopt;
    return value.value().data;
}

// b at a leaf; at node(l, v, r), the function over the folded left, the value and the folded right
PROG_INTERPRETER_TEMPLATE std::optional<const expr*> PROG_INTERPRETER::fold_tree(const prog_value& function,
                                                                                const expr* base, const expr* tree,
                                                                                size_t& steps) {
    const expr::functor* functor = std::get_if<expr::functor>(&tree->content);
    if (functor == nullptr)
        return std::nullopt;
    if (functor->id == symbols_.leaf && functor->args.empty())
        return base;
    if (functor->id != symbols_.node || functor->args.size() != 3)
        return std::nullopt;
    const std::optional<const expr*> left = fold_tree(function, base, functor->args[0], steps);
    if (!left.has_value())
        return std::nullopt;
    const std::optional<const expr*> right = fold_tree(function, base, functor->args[2], steps);
    if (!right.has_value())
        return std::nullopt;
    return apply_data(function, {left.value(), functor->args[1], right.value()}, steps);
}

PROG_INTERPRETER_TEMPLATE const expr* PROG_INTERPRETER::make_truth(bool truth) {
    return make_literal_.make_literal(integer(truth ? 1 : 0));
}

PROG_INTERPRETER_TEMPLATE bool PROG_INTERPRETER::holds_hole(const expr* e) const {
    return find_hole_.find_hole(e) != nullptr;
}

PROG_INTERPRETER_TEMPLATE prog_value PROG_INTERPRETER::make_data(const expr* data) {
    return prog_value{.data = data, .body = nullptr, .arity = 0, .captured = nullptr};
}

PROG_INTERPRETER_TEMPLATE typename PROG_INTERPRETER::env_t PROG_INTERPRETER::push(const env_t& env,
                                                                                const prog_value& value) {
    return std::make_shared<const prog_frame>(prog_frame{.value = value, .next = env});
}

#undef PROG_INTERPRETER
#undef PROG_INTERPRETER_TEMPLATE

#endif
