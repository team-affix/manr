#ifndef PROG_ENUMERATOR_HPP
#define PROG_ENUMERATOR_HPP

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_enumeration.hpp"
#include "value_objects/prog_spec.hpp"
#include "value_objects/prog_symbols.hpp"

constexpr size_t k_prog_default_max_size = 15;
constexpr size_t k_prog_default_max_body_size = 5;
constexpr size_t k_prog_default_max_base_size = 2;
constexpr size_t k_prog_max_unary_body_size = 8;
constexpr size_t k_prog_max_deduced_list_size = 3;
constexpr size_t k_prog_max_fold_body_size = 3;
constexpr size_t k_prog_max_bank = 2000;

// The smallest term of `prog_symbols` an enumeration (`prog_enumeration`) asks for, found by bottom-up enumeration by
// size, so the first term that matches is the smallest one the grammar has (the MDL model, up to the grammar). Data
// of any shape: the variables are typed by their values (an integer, a list of integers, a list of lists, a tree of
// `leaf` and `node(l, v, r)`, a record `c(a, b, ...)` of integers, a list of records). The grammar is typed:
// arithmetic, comparisons and connectives over integers; the list primitives; `map`, `filter`, `fold`, `scan` and
// `zipwith` with lambda bodies; `tfold` and `node` over trees; `field` of records; `reachable` over a list of edges. A
// lambda's body is enumerated in its own context, the enclosing one plus its parameters, so a body can read an outer
// input (`filter(lam(eq(#0, #2)), #0)`), nested two lambdas deep.
//
// Equivalent terms are pruned by their values (observational equivalence): a term is kept only when its values on
// the context's probe environments differ from every smaller term's. At the top, the environments are the
// enumeration's (a program's probes: a term matching their outputs is then checked on every environment of the
// specification, and the search stops at the first that passes; or a hole's scope: a term is checked through its
// frames); a lambda's parameters range over values pooled from the data (its integers, lists and their suffixes,
// subtrees, records), several per enclosing environment. The search stops at the enumeration's size (at most
// `max_size` nodes) or its terms. A lambda body has at most `max_body_size` nodes (one fewer two lambdas deep), and
// the base of a fold, scan or tree fold at most `max_base_size`; a commutative operation is built in one order of its
// arguments, and no operation on literals alone (its value is a literal already). For a program, deductions read
// larger programs backwards from the outputs over the terms built so far (arithmetic, element-wise lists, folds).
template<typename IInterpret, typename IMatchRelation, typename IFindLiteralValue, typename IMakeLiteral,
         typename IMakeIndex, typename IMakeFunctor, typename IFindElements, typename IMakeLambda,
         typename IMeasureCost>
struct prog_enumerator {
    prog_enumerator(IInterpret& interpret,
                    IMatchRelation& match_relation,
                    IFindLiteralValue& find_literal_value,
                    IMakeLiteral& make_literal,
                    IMakeIndex& make_index,
                    IMakeFunctor& make_functor,
                    IFindElements& find_elements,
                    IMakeLambda& make_lambda,
                    IMeasureCost& measure_cost,
                    prog_symbols symbols,
                    size_t max_size = k_prog_default_max_size,
                    size_t max_body_size = k_prog_default_max_body_size,
                    size_t max_base_size = k_prog_default_max_base_size);
    std::optional<const expr*> enumerate(const prog_enumeration& enumeration);
private:
    // value types
    static constexpr uint8_t k_integer = 0;
    static constexpr uint8_t k_integers = 1;
    static constexpr uint8_t k_lists = 2;
    static constexpr uint8_t k_tree = 3;
    static constexpr uint8_t k_record = 4;
    static constexpr uint8_t k_records = 5;
    static constexpr uint8_t k_types = 6;
    static constexpr uint8_t k_unknown = 255;
    // lambdas nest at most this deep
    static constexpr size_t k_max_depth = 2;
    // a pool holds at most this many integers, or values of any other type
    static constexpr size_t k_max_integer_pool = 10;
    static constexpr size_t k_max_pool = 8;
    // a lambda's environments: about `k_extension_envs` in all, at least `k_min_draws` per enclosing environment, each
    // parameter's value drawn from its pool at a position spread by the strides
    static constexpr size_t k_extension_envs = 48;
    static constexpr size_t k_min_draws = 2;
    static constexpr size_t k_env_stride = 7;
    static constexpr size_t k_draw_stride = 3;
    static constexpr size_t k_parameter_draw_stride = 2;
    static constexpr size_t k_parameter_stride = 5;
    // a fold over a list term reads list terms of at most this many nodes
    static constexpr size_t k_max_folded_list_size = 8;

    using values_t = std::vector<const expr*>;
    using signature_t = std::vector<const expr*>;
    struct term {
        const expr* expression;
        signature_t values;
        auto operator<=>(const term&) const = default;
    };
    struct context {
        std::vector<uint8_t> types;
        size_t max_size;
        std::vector<values_t> envs;
        std::vector<std::vector<std::vector<term>>> bank;  // by type, then size
        std::vector<std::map<signature_t, const expr*>> seen;  // by type: each signature's first (smallest) term
        size_t depth;
        auto operator<=>(const context&) const = default;
    };
    // an argument of a production: data of a type, a lambda (its parameters and body type), or a literal index
    struct argument {
        uint8_t type;
        std::vector<uint8_t> parameters;
        bool lambda;
        std::optional<integer> literal;
        size_t limit;
        auto operator<=>(const argument&) const = default;
    };
    struct production {
        uint32_t symbol;
        uint8_t result;
        std::vector<argument> args;
        bool commutative;
        auto operator<=>(const production&) const = default;
    };

    std::optional<uint8_t> find_common_type(const values_t& values) const;
    uint8_t find_type(const expr* value) const;
    std::vector<production> make_productions() const;
    static argument make_data_argument(uint8_t type);
    argument make_base_argument(uint8_t type) const;
    static argument make_function_argument(std::vector<uint8_t> parameters, uint8_t body);
    static argument make_literal_argument(const integer& value);
    size_t intern_context(const std::vector<uint8_t>& types, const std::vector<values_t>& envs, size_t depth,
                          size_t limit);
    void make_child_contexts(size_t index);
    std::vector<values_t> extend_envs(const std::vector<values_t>& envs, const std::vector<uint8_t>& parameters);
    void grow(size_t index, size_t size);
    void grow_leaves(size_t index);
    void combine(size_t index, const production& candidate, size_t position, size_t remaining,
                 std::vector<const expr*>& args);
    bool holds_literals_only(const std::vector<const expr*>& args) const;
    void try_admit(size_t index, uint8_t type, size_t size, const expr* e);
    bool available(const context& scope, uint8_t type) const;
    void deduce(size_t size, bool short_of_bodies);
    void deduce_arithmetic(size_t size);
    const expr* find_fitting_term(const context& top, const signature_t& needed, size_t size) const;
    void deduce_element_wise(size_t size);
    void deduce_map(const term& list, size_t child, const std::vector<values_t>& outputs);
    void deduce_zip_with(const term& first, const term& second, size_t child, const std::vector<values_t>& outputs);
    void deduce_scan(const term& list, size_t child, const std::vector<values_t>& outputs);
    void deduce_folds(size_t size, bool short_of_bodies);
    void deduce_folds_over_terms();
    std::vector<const expr*> find_bases(const context& scope, uint8_t type) const;
    std::optional<size_t> find_production(uint32_t symbol, const std::vector<uint8_t>& parameters, uint8_t over) const;
    const expr* find_body(size_t child, uint8_t type, const std::vector<values_t>& envs, const values_t& outputs);
    void try_improve(const expr* e);
    bool try_accept(const term& candidate);
    const expr* fill_frame(const expr* frame, const expr* content);
    void collect_pools(const expr* value);

    IInterpret& interpret_;
    IMatchRelation& match_relation_;
    IFindLiteralValue& find_literal_value_;
    IMakeLiteral& make_literal_;
    IMakeIndex& make_index_;
    IMakeFunctor& make_functor_;
    IFindElements& find_elements_;
    IMakeLambda& make_lambda_;
    IMeasureCost& measure_cost_;
    prog_symbols symbols_;
    size_t max_size_;
    size_t max_body_size_;
    size_t max_base_size_;
    std::vector<production> productions_;
    std::vector<context> contexts_;
    std::map<std::vector<uint8_t>, size_t> context_index_;
    std::vector<std::vector<const expr*>> pools_;  // by type
    std::map<std::vector<size_t>, size_t> children_;  // per (context, production, argument): the lambda's context
    size_t terms_;
    size_t current_size_;
    size_t top_;
    uint8_t output_type_;
    prog_spec spec_;
    std::optional<const expr*> found_;
    std::optional<const expr*> deduced_;
    size_t deduced_size_;
    values_t probe_outputs_;
    size_t budget_;
    std::vector<const expr*> frames_;
    const expr* marker_;
};

#define PROG_ENUMERATOR_TEMPLATE                                                                              \
    template<typename IInterpret, typename IMatchRelation, typename IFindLiteralValue, typename IMakeLiteral, \
             typename IMakeIndex, typename IMakeFunctor, typename IFindElements, typename IMakeLambda,       \
             typename IMeasureCost>
#define PROG_ENUMERATOR                                                                                       \
    prog_enumerator<IInterpret, IMatchRelation, IFindLiteralValue, IMakeLiteral, IMakeIndex, IMakeFunctor,   \
                    IFindElements, IMakeLambda, IMeasureCost>

PROG_ENUMERATOR_TEMPLATE PROG_ENUMERATOR::prog_enumerator(IInterpret& interpret,
                                                          IMatchRelation& match_relation,
                                                          IFindLiteralValue& find_literal_value,
                                                          IMakeLiteral& make_literal,
                                                          IMakeIndex& make_index,
                                                          IMakeFunctor& make_functor,
                                                          IFindElements& find_elements,
                                                          IMakeLambda& make_lambda,
                                                          IMeasureCost& measure_cost,
                                                          prog_symbols symbols,
                                                          size_t max_size,
                                                          size_t max_body_size,
                                                          size_t max_base_size)
    : interpret_(interpret)
    , match_relation_(match_relation)
    , find_literal_value_(find_literal_value)
    , make_literal_(make_literal)
    , make_index_(make_index)
    , make_functor_(make_functor)
    , find_elements_(find_elements)
    , make_lambda_(make_lambda)
    , measure_cost_(measure_cost)
    , symbols_(symbols)
    , max_size_(max_size)
    , max_body_size_(max_body_size)
    , max_base_size_(max_base_size)
    , productions_(make_productions())
    , contexts_()
    , context_index_()
    , pools_()
    , children_()
    , terms_(0)
    , current_size_(0)
    , top_(0)
    , output_type_(k_unknown)
    , spec_()
    , found_()
    , deduced_()
    , deduced_size_(0)
    , probe_outputs_()
    , budget_(0)
    , frames_()
    , marker_(nullptr) {}

// the search over the enumeration's environments (a program's probes, or a hole's scope) for a term of the
// exemplars' type
PROG_ENUMERATOR_TEMPLATE std::optional<const expr*> PROG_ENUMERATOR::enumerate(const prog_enumeration& enumeration) {
    const std::vector<values_t>& scope_envs = enumeration.envs;
    spec_ = enumeration.spec;
    frames_ = enumeration.frames;
    marker_ = enumeration.marker;
    // a program's probes are the specification's first environments; the rest only check a candidate that matches them
    const size_t probes = frames_.empty() ? scope_envs.size() : 0;
    probe_outputs_.assign(spec_.outputs.begin(), spec_.outputs.begin() + static_cast<long>(probes));
    std::vector<uint8_t> input_types;
    for (size_t position = 0; position < scope_envs[0].size(); ++position) {
        values_t column;
        for (const values_t& env : scope_envs) {
            if (env.size() != scope_envs[0].size())
                return std::nullopt;
            column.push_back(env[position]);
        }
        const std::optional<uint8_t> type = find_common_type(column);
        if (!type.has_value())
            return std::nullopt;
        input_types.push_back(type.value());
    }
    const std::optional<uint8_t> output_type = find_common_type(enumeration.exemplars);
    if (!output_type.has_value() || output_type.value() == k_unknown)
        return std::nullopt;
    const size_t max_size = std::min(enumeration.max_size, max_size_);
    contexts_.clear();
    context_index_.clear();
    children_.clear();
    terms_ = 0;
    budget_ = enumeration.max_terms;
    pools_.assign(k_types, {});
    pools_[k_integer] = {make_literal_.make_literal(integer(0)), make_literal_.make_literal(integer(1))};
    pools_[k_integers] = {make_functor_.make_functor(symbols_.nil, {})};
    pools_[k_tree] = {make_functor_.make_functor(symbols_.leaf, {})};
    for (const values_t& env : scope_envs)
        for (const expr* input : env)
            collect_pools(input);
    for (const expr* output : spec_.outputs)
        collect_pools(output);
    found_.reset();
    deduced_.reset();
    output_type_ = output_type.value();
    top_ = intern_context(input_types, scope_envs, 0, max_size);
    // contexts are made before any term: every lambda body needs its bank from size 1
    for (size_t index = 0; index < contexts_.size(); ++index)
        make_child_contexts(index);
    // bottom-up by size; after each size, the deductions may propose a larger program, kept while nothing smaller
    // turns up
    size_t reached = 0;
    for (size_t size = 1; size <= max_size && terms_ < budget_ && !found_.has_value(); ++size) {
        for (size_t index = 0; index < contexts_.size() && !found_.has_value(); ++index)
            grow(index, size);
        if (found_.has_value() || !frames_.empty())
            continue;
        reached = size;
        deduce(size, false);
        if (deduced_.has_value() && deduced_size_ <= size + 1)
            break;
    }
    // a budget spent before the bodies were complete: the deductions still read what was built (not the folds over
    // every list term: on long inputs their evaluations take minutes)
    const bool short_of_bodies = frames_.empty() && !found_.has_value() && reached < k_prog_max_unary_body_size
                                 && !deduced_.has_value();
    if (short_of_bodies)
        deduce(k_prog_max_unary_body_size, true);
    return found_.has_value() ? found_ : deduced_;
}

// the type all these values share (an empty list is any list: the most specific type seen)
PROG_ENUMERATOR_TEMPLATE std::optional<uint8_t> PROG_ENUMERATOR::find_common_type(
    const values_t& values) const {
    uint8_t common = k_unknown;
    for (const expr* value : values) {
        const uint8_t type = find_type(value);
        if (type == k_unknown)
            return std::nullopt;
        const bool refine = common == k_integers && (type == k_lists || type == k_records);
        const bool general = type == k_integers && (common == k_lists || common == k_records);
        if (common == k_unknown || refine)
            common = type;
        if (type != common && !general)
            return std::nullopt;
    }
    if (common == k_unknown)
        return std::nullopt;
    return common;
}

PROG_ENUMERATOR_TEMPLATE uint8_t PROG_ENUMERATOR::find_type(const expr* value) const {
    if (find_literal_value_.find_value(value).has_value())
        return k_integer;
    const expr::functor* functor = std::get_if<expr::functor>(&value->content);
    if (functor == nullptr)
        return k_unknown;
    if (functor->id == symbols_.leaf || functor->id == symbols_.node)
        return k_tree;
    if (functor->id == symbols_.nil)
        return k_integers;
    if (functor->id == symbols_.cons && functor->args.size() == 2) {
        const uint8_t element = find_type(functor->args[0]);
        if (element == k_integer)
            return k_integers;
        if (element == k_integers)
            return k_lists;
        if (element == k_record)
            return k_records;
        return k_unknown;
    }
    if (functor->args.empty())
        return k_unknown;
    for (const expr* arg : functor->args)
        if (!find_literal_value_.find_value(arg).has_value())
            return k_unknown;
    return k_record;
}

// The grammar, by result type. Within a type, the order is the order terms enter a bank, which matters when a bank
// fills: higher-order programs and list primitives first, arithmetic last.
PROG_ENUMERATOR_TEMPLATE std::vector<typename PROG_ENUMERATOR::production> PROG_ENUMERATOR::make_productions() const {
    std::vector<production> productions;
    const argument integer_data = make_data_argument(k_integer);
    const argument integers_data = make_data_argument(k_integers);
    const argument integer_base = make_base_argument(k_integer);
    const argument integers_base = make_base_argument(k_integers);
    const std::vector<uint8_t> two_integers{k_integer, k_integer};
    // integers
    productions.push_back(production{
        .symbol = symbols_.fold, .result = k_integer,
        .args = {make_function_argument(two_integers, k_integer), integer_base, integers_data},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.fold, .result = k_integer,
        .args = {make_function_argument({k_integer, k_integers}, k_integer), integer_base, make_data_argument(k_lists)},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.fold, .result = k_integer,
        .args = {make_function_argument({k_integer, k_record}, k_integer), integer_base,
                 make_data_argument(k_records)},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.tree_fold, .result = k_integer,
        .args = {make_function_argument({k_integer, k_integer, k_integer}, k_integer), integer_base,
                 make_data_argument(k_tree)},
        .commutative = false});
    for (const uint8_t list : {k_integers, k_lists, k_records})
        productions.push_back(production{.symbol = symbols_.length, .result = k_integer,
                                         .args = {make_data_argument(list)}, .commutative = false});
    productions.push_back(production{.symbol = symbols_.head, .result = k_integer, .args = {integers_data},
                                     .commutative = false});
    productions.push_back(production{.symbol = symbols_.member, .result = k_integer,
                                     .args = {integer_data, integers_data}, .commutative = false});
    productions.push_back(production{.symbol = symbols_.field, .result = k_integer,
                                     .args = {make_literal_argument(integer(0)), make_data_argument(k_record)},
                                     .commutative = false});
    productions.push_back(production{.symbol = symbols_.field, .result = k_integer,
                                     .args = {make_literal_argument(integer(1)), make_data_argument(k_record)},
                                     .commutative = false});
    productions.push_back(production{.symbol = symbols_.equal, .result = k_integer,
                                     .args = {integers_data, integers_data}, .commutative = true});
    for (const uint32_t operation : {symbols_.add, symbols_.sub, symbols_.mul, symbols_.max, symbols_.min,
                                     symbols_.less, symbols_.less_equal, symbols_.equal, symbols_.conjunction,
                                     symbols_.disjunction}) {
        const bool commutative =
            operation != symbols_.sub && operation != symbols_.less && operation != symbols_.less_equal;
        productions.push_back(production{.symbol = operation, .result = k_integer,
                                         .args = {integer_data, integer_data}, .commutative = commutative});
    }
    productions.push_back(production{.symbol = symbols_.negation, .result = k_integer, .args = {integer_data},
                                     .commutative = false});
    productions.push_back(production{.symbol = symbols_.mod, .result = k_integer,
                                     .args = {integer_data, integer_data}, .commutative = false});
    // lists of integers
    productions.push_back(production{
        .symbol = symbols_.map, .result = k_integers,
        .args = {make_function_argument({k_integer}, k_integer), integers_data}, .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.map, .result = k_integers,
        .args = {make_function_argument({k_integers}, k_integer), make_data_argument(k_lists)},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.map, .result = k_integers,
        .args = {make_function_argument({k_record}, k_integer), make_data_argument(k_records)},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.filter, .result = k_integers,
        .args = {make_function_argument({k_integer}, k_integer), integers_data}, .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.scan, .result = k_integers,
        .args = {make_function_argument(two_integers, k_integer), integer_base, integers_data},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.zip_with, .result = k_integers,
        .args = {make_function_argument(two_integers, k_integer), integers_data, integers_data},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.fold, .result = k_integers,
        .args = {make_function_argument({k_integers, k_integer}, k_integers), integers_base, integers_data},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.fold, .result = k_integers,
        .args = {make_function_argument({k_integers, k_integers}, k_integers), integers_base,
                 make_data_argument(k_lists)},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.tree_fold, .result = k_integers,
        .args = {make_function_argument({k_integers, k_integer, k_integers}, k_integers), integers_base,
                 make_data_argument(k_tree)},
        .commutative = false});
    productions.push_back(production{.symbol = symbols_.reachable, .result = k_integers,
                                     .args = {make_data_argument(k_records), integer_data}, .commutative = false});
    for (const uint32_t operation : {symbols_.tail, symbols_.reverse, symbols_.sort, symbols_.unique})
        productions.push_back(production{.symbol = operation, .result = k_integers, .args = {integers_data},
                                         .commutative = false});
    productions.push_back(production{.symbol = symbols_.head, .result = k_integers,
                                     .args = {make_data_argument(k_lists)}, .commutative = false});
    productions.push_back(production{.symbol = symbols_.append, .result = k_integers,
                                     .args = {integers_data, integers_data}, .commutative = false});
    productions.push_back(production{.symbol = symbols_.cons, .result = k_integers,
                                     .args = {integer_data, integers_data}, .commutative = false});
    // lists of lists, trees, records
    for (const uint32_t operation : {symbols_.tail, symbols_.reverse})
        productions.push_back(production{.symbol = operation, .result = k_lists,
                                         .args = {make_data_argument(k_lists)}, .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.tree_fold, .result = k_tree,
        .args = {make_function_argument({k_tree, k_integer, k_tree}, k_tree), make_base_argument(k_tree),
                 make_data_argument(k_tree)},
        .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.node, .result = k_tree,
        .args = {make_data_argument(k_tree), integer_data, make_data_argument(k_tree)}, .commutative = false});
    productions.push_back(production{.symbol = symbols_.head, .result = k_record,
                                     .args = {make_data_argument(k_records)}, .commutative = false});
    productions.push_back(production{.symbol = symbols_.tail, .result = k_records,
                                     .args = {make_data_argument(k_records)}, .commutative = false});
    productions.push_back(production{
        .symbol = symbols_.filter, .result = k_records,
        .args = {make_function_argument({k_record}, k_integer), make_data_argument(k_records)},
        .commutative = false});
    return productions;
}

PROG_ENUMERATOR_TEMPLATE typename PROG_ENUMERATOR::argument
PROG_ENUMERATOR::make_data_argument(uint8_t type) {
    return argument{.type = type, .parameters = {}, .lambda = false, .literal = std::nullopt, .limit = 0};
}

// the base of a fold, scan or tree fold: data of a few nodes
PROG_ENUMERATOR_TEMPLATE typename PROG_ENUMERATOR::argument
PROG_ENUMERATOR::make_base_argument(uint8_t type) const {
    return argument{.type = type, .parameters = {}, .lambda = false, .literal = std::nullopt, .limit = max_base_size_};
}

PROG_ENUMERATOR_TEMPLATE typename PROG_ENUMERATOR::argument
PROG_ENUMERATOR::make_function_argument(std::vector<uint8_t> parameters, uint8_t body) {
    return argument{.type = body, .parameters = std::move(parameters), .lambda = true, .literal = std::nullopt,
                    .limit = 0};
}

PROG_ENUMERATOR_TEMPLATE typename PROG_ENUMERATOR::argument
PROG_ENUMERATOR::make_literal_argument(const integer& value) {
    return argument{.type = k_integer, .parameters = {}, .lambda = false, .literal = value, .limit = 0};
}

// the context of these variable types (innermost last) over these environments, made when new
PROG_ENUMERATOR_TEMPLATE size_t PROG_ENUMERATOR::intern_context(
    const std::vector<uint8_t>& types, const std::vector<values_t>& envs, size_t depth, size_t limit) {
    const auto known = context_index_.find(types);
    if (known != context_index_.end())
        return known->second;
    context made{.types = types, .max_size = limit, .envs = envs, .bank = {}, .seen = {}, .depth = depth};
    made.bank.assign(k_types, std::vector<std::vector<term>>(max_size_ + 1));
    made.seen.assign(k_types, {});
    contexts_.push_back(std::move(made));
    context_index_.emplace(types, contexts_.size() - 1);
    return contexts_.size() - 1;
}

// the contexts of the lambdas the productions can use here, two lambdas deep at most
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::make_child_contexts(size_t index) {
    if (contexts_[index].depth >= k_max_depth)
        return;
    for (size_t production_index = 0; production_index < productions_.size(); ++production_index) {
        const production& candidate = productions_[production_index];
        for (size_t argument_index = 0; argument_index < candidate.args.size(); ++argument_index) {
            const argument& arg = candidate.args[argument_index];
            if (!arg.lambda)
                continue;
            const uint8_t over = candidate.args.back().type;
            if (!available(contexts_[index], over))
                continue;
            std::vector<uint8_t> types = contexts_[index].types;
            types.insert(types.end(), arg.parameters.begin(), arg.parameters.end());
            const std::vector<values_t> envs = extend_envs(contexts_[index].envs, arg.parameters);
            const size_t depth = contexts_[index].depth + 1;
            const size_t body = arg.parameters.size() == 1 ? k_prog_max_unary_body_size : max_body_size_;
            // nested two deep: a filter or map inside a step (one node fewer), a fold inside a map (two fewer)
            const size_t nested = arg.parameters.size() == 1 ? max_body_size_ - 1 : max_body_size_ - 2;
            const size_t child = intern_context(types, envs, depth, depth == 1 ? body : nested);
            children_.emplace(std::vector<size_t>{index, production_index, argument_index}, child);
        }
    }
}

// each environment extended by parameter values from the pools, a bounded number per environment
PROG_ENUMERATOR_TEMPLATE std::vector<typename PROG_ENUMERATOR::values_t>
PROG_ENUMERATOR::extend_envs(const std::vector<values_t>& envs, const std::vector<uint8_t>& parameters) {
    std::vector<values_t> extended;
    const size_t per_env = std::max<size_t>(k_min_draws, k_extension_envs / std::max<size_t>(1, envs.size()));
    for (size_t env_index = 0; env_index < envs.size(); ++env_index) {
        for (size_t draw = 0; draw < per_env; ++draw) {
            values_t env = envs[env_index];
            bool complete = true;
            for (size_t parameter = 0; parameter < parameters.size(); ++parameter) {
                const std::vector<const expr*>& pool = pools_[parameters[parameter]];
                if (pool.empty()) {
                    complete = false;
                    break;
                }
                const size_t spread = env_index * k_env_stride
                                      + draw * (k_draw_stride + k_parameter_draw_stride * parameter)
                                      + parameter * k_parameter_stride;
                env.push_back(pool[spread % pool.size()]);
            }
            if (complete)
                extended.push_back(env);
        }
    }
    return extended;
}

PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::grow(size_t index, size_t size) {
    const context& scope = contexts_[index];
    if (size > scope.max_size)
        return;
    if (size == 1) {
        grow_leaves(index);
        return;
    }
    for (const production& candidate : productions_) {
        bool usable = available(scope, candidate.result);
        for (const argument& arg : candidate.args)
            usable = usable && (arg.lambda || arg.literal.has_value() || available(scope, arg.type));
        if (!usable)
            continue;
        current_size_ = size;
        std::vector<const expr*> args;
        combine(index, candidate, 0, size - 1, args);
        if (terms_ >= budget_)
            return;
    }
}

// the terms of one node: the variables, small literals, the empty list and leaf, and at the top the data's integers
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::grow_leaves(size_t index) {
    const context& scope = contexts_[index];
    for (size_t variable = 0; variable < scope.types.size(); ++variable)
        try_admit(index, scope.types[scope.types.size() - 1 - variable], 1, make_index_.make_index(variable));
    for (const integer& value : {integer(0), integer(1), integer(2)})
        try_admit(index, k_integer, 1, make_literal_.make_literal(value));
    try_admit(index, k_integers, 1, make_functor_.make_functor(symbols_.nil, {}));
    if (available(scope, k_tree))
        try_admit(index, k_tree, 1, make_functor_.make_functor(symbols_.leaf, {}));
    // the data's own integers as literals at the top only (a node to search for, a constant offset)
    if (scope.depth != 0)
        return;
    for (const expr* literal : pools_[k_integer])
        try_admit(index, k_integer, 1, literal);
}

// every way to fill the production's arguments from `position` on with `remaining` nodes
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::combine(size_t index, const production& candidate, size_t position,
                                                       size_t remaining, std::vector<const expr*>& args) {
    if (terms_ >= budget_)
        return;
    if (position == candidate.args.size()) {
        if (remaining != 0)
            return;
        // one order of a commutative operation's arguments, and nothing on literals alone
        const bool reordered = candidate.commutative && args.size() == 2 && args[1] < args[0];
        if (reordered || holds_literals_only(args))
            return;
        try_admit(index, candidate.result, current_size_, make_functor_.make_functor(candidate.symbol, args));
        return;
    }
    // a full bank stops the whole production at this size
    if (contexts_[index].bank[candidate.result][current_size_].size() >= k_prog_max_bank)
        return;
    const argument& arg = candidate.args[position];
    const size_t later = candidate.args.size() - position - 1;  // at least one node for each later argument
    if (remaining < 1 + later)
        return;
    if (arg.literal.has_value()) {
        args.push_back(make_literal_.make_literal(arg.literal.value()));
        combine(index, candidate, position + 1, remaining - 1, args);
        args.pop_back();
        return;
    }
    const size_t overhead = arg.lambda ? (arg.parameters.size() == 3 ? 2 : arg.parameters.size()) : 0;
    const size_t source = arg.lambda ? 0 : index;
    std::optional<size_t> child;
    if (arg.lambda) {
        const auto found = children_.find(
            std::vector<size_t>{index, static_cast<size_t>(&candidate - productions_.data()), position});
        if (found == children_.end())
            return;
        child = found->second;
    }
    const size_t bank = child.has_value() ? child.value() : source;
    for (size_t size = 1; size + overhead + later <= remaining && (arg.limit == 0 || size <= arg.limit); ++size) {
        for (const term& operand : contexts_[bank].bank[arg.type][size]) {
            args.push_back(arg.lambda ? make_lambda_.make_lambda(arg.parameters.size(), operand.expression)
                                      : operand.expression);
            combine(index, candidate, position + 1, remaining - size - overhead, args);
            args.pop_back();
            if (terms_ >= budget_)
                return;
        }
    }
}

PROG_ENUMERATOR_TEMPLATE bool PROG_ENUMERATOR::holds_literals_only(const std::vector<const expr*>& args) const {
    for (const expr* arg : args)
        if (!find_literal_value_.find_value(arg).has_value())
            return false;
    return true;
}

// keeps a term of this type whose values differ from every kept term's, at its size
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::try_admit(size_t index, uint8_t type, size_t size, const expr* e) {
    ++terms_;
    context& scope = contexts_[index];
    if (size > scope.max_size || scope.bank[type][size].size() >= k_prog_max_bank)
        return;
    signature_t values;
    values.reserve(scope.envs.size());
    bool defined = false;
    for (const values_t& env : scope.envs) {
        const std::optional<const expr*> value = interpret_.interpret(e, env, {});
        values.push_back(value.has_value() ? value.value() : nullptr);
        defined = defined || value.has_value();
    }
    if (!defined)
        return;
    const bool fresh = scope.seen[type].emplace(values, e).second;
    if (!fresh)
        return;
    scope.bank[type][size].push_back(term{.expression = e, .values = std::move(values)});
    const bool candidate = index == top_ && type == output_type_;
    if (!candidate || !try_accept(scope.bank[type][size].back()))
        return;
    found_ = frames_.empty() ? e : found_;
    terms_ = budget_;
}

// The deductions: programs read backwards from the outputs, over the terms the enumeration has so far.
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce(size_t size, bool short_of_bodies) {
    const bool exact = spec_.relation == k_prog_relation_equal;
    if (exact && output_type_ == k_integer)
        deduce_arithmetic(size);
    if (exact && output_type_ == k_integers)
        deduce_element_wise(size);
    deduce_folds(size, short_of_bodies);
}

// fold(f, b, L) over list terms the enumeration built (not only the inputs), with bodies of
// `k_prog_max_fold_body_size` nodes and the base read from the samples where L is empty (or 0 and 1): a fold of a
// computed list (a dot product)
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_folds_over_terms() {
    const context& top = contexts_[top_];
    if (output_type_ != k_integer)
        return;
    const std::optional<size_t> production = find_production(symbols_.fold, {k_integer, k_integer}, k_integers);
    if (!production.has_value())
        return;
    const auto child = children_.find(std::vector<size_t>{top_, production.value(), 0});
    if (child == children_.end())
        return;
    const context& bodies = contexts_[child->second];
    const expr* nil = make_functor_.make_functor(symbols_.nil, {});
    for (size_t list_size = 2; list_size <= std::min(top.max_size, k_max_folded_list_size); ++list_size) {
        for (const term& list : top.bank[k_integers][list_size]) {
            std::vector<const expr*> bases;
            for (size_t probe = 0; probe < list.values.size(); ++probe) {
                const bool empty = list.values[probe] == nil;
                if (empty && std::find(bases.begin(), bases.end(), probe_outputs_[probe]) == bases.end())
                    bases.push_back(probe_outputs_[probe]);
            }
            if (bases.size() > 1)
                continue;
            if (bases.empty())
                bases = {make_literal_.make_literal(integer(0)), make_literal_.make_literal(integer(1))};
            for (const expr* base : bases)
                for (const term& body : bodies.bank[k_integer][k_prog_max_fold_body_size])
                    try_improve(make_functor_.make_functor(
                        symbols_.fold, {make_lambda_.make_lambda(2, body.expression), base, list.expression}));
        }
    }
}

// fold(f, b, L) and tfold(f, b, T) over the inputs: b is the output at an empty input (or a small term), and f is
// screened on the inputs whose parts are all empty (a one-element list, a node over two leaves), then checked whole
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_folds(size_t size, bool short_of_bodies) {
    if (size != k_prog_max_unary_body_size)
        return;
    if (!short_of_bodies)
        deduce_folds_over_terms();
    const context& top = contexts_[top_];
    const uint8_t element_of[k_types] = {k_unknown, k_integer, k_integers, k_unknown, k_unknown, k_record};
    for (size_t variable = 0; variable < top.types.size(); ++variable) {
        const uint8_t type = top.types[top.types.size() - 1 - variable];
        const bool tree = type == k_tree;
        const uint8_t element = tree ? k_integer : element_of[type];
        if (element == k_unknown)
            continue;
        const std::vector<uint8_t> parameters =
            tree ? std::vector<uint8_t>{output_type_, k_integer, output_type_}
                 : std::vector<uint8_t>{output_type_, element};
        const std::optional<size_t> production =
            find_production(tree ? symbols_.tree_fold : symbols_.fold, parameters, type);
        if (!production.has_value())
            continue;
        const auto child = children_.find(std::vector<size_t>{top_, production.value(), 0});
        if (child == children_.end())
            continue;
        const expr* input = make_index_.make_index(variable);
        // the base: the output at an empty input, else every small term of the output's type
        std::vector<const expr*> bases;
        for (size_t probe = 0; probe < top.envs.size(); ++probe) {
            const expr* value = top.envs[probe][top.envs[probe].size() - 1 - variable];
            const expr::functor* functor = std::get_if<expr::functor>(&value->content);
            const bool empty = functor != nullptr && functor->args.empty()
                               && (functor->id == symbols_.nil || functor->id == symbols_.leaf);
            if (empty && std::find(bases.begin(), bases.end(), probe_outputs_[probe]) == bases.end())
                bases.push_back(probe_outputs_[probe]);
        }
        if (bases.empty())
            bases = find_bases(top, output_type_);
        for (const expr* base : bases) {
            // the screen: f(b, h) for one-element lists, f(b, v, b) for nodes over two leaves
            std::vector<values_t> envs;
            values_t wanted;
            for (size_t probe = 0; probe < top.envs.size(); ++probe) {
                const expr* value = top.envs[probe][top.envs[probe].size() - 1 - variable];
                const expr::functor* functor = std::get_if<expr::functor>(&value->content);
                if (functor == nullptr)
                    continue;
                const bool single = !tree && functor->id == symbols_.cons && functor->args.size() == 2
                                    && std::get<expr::functor>(functor->args[1]->content).id == symbols_.nil;
                const bool twig = tree && functor->id == symbols_.node && functor->args.size() == 3
                                  && std::get<expr::functor>(functor->args[0]->content).id == symbols_.leaf
                                  && std::get<expr::functor>(functor->args[2]->content).id == symbols_.leaf;
                if (!single && !twig)
                    continue;
                values_t env = top.envs[probe];
                if (single) {
                    env.push_back(base);
                    env.push_back(functor->args[0]);
                }
                if (twig) {
                    env.push_back(base);
                    env.push_back(functor->args[1]);
                    env.push_back(base);
                }
                envs.push_back(env);
                wanted.push_back(probe_outputs_[probe]);
            }
            const context& bodies = contexts_[child->second];
            for (size_t body_size = 1; body_size <= bodies.max_size; ++body_size) {
                for (const term& body : bodies.bank[output_type_][body_size]) {
                    bool screened = true;
                    for (size_t screen = 0; screen < envs.size() && screened; ++screen) {
                        const std::optional<const expr*> value =
                            interpret_.interpret(body.expression, envs[screen], {});
                        screened = value.has_value()
                                   && match_relation_.match(spec_.relation, value.value(), wanted[screen]);
                    }
                    if (!screened)
                        continue;
                    const expr* function = make_lambda_.make_lambda(parameters.size(), body.expression);
                    try_improve(make_functor_.make_functor(tree ? symbols_.tree_fold : symbols_.fold,
                                                           {function, base, input}));
                }
            }
        }
    }
}

// the terms a fold's or scan's base may be: every term of this type of at most `max_base_size` nodes, smallest first
PROG_ENUMERATOR_TEMPLATE std::vector<const expr*> PROG_ENUMERATOR::find_bases(const context& scope,
                                                                              uint8_t type) const {
    std::vector<const expr*> bases;
    for (size_t base_size = 1; base_size <= max_base_size_; ++base_size)
        for (const term& base : scope.bank[type][base_size])
            bases.push_back(base.expression);
    return bases;
}

// out = A op B for op in +, -, *: for each integer term A, the values B must have, looked up among the terms by value
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_arithmetic(size_t size) {
    const context& top = contexts_[top_];
    std::vector<integer> wanted;
    for (const expr* output : probe_outputs_) {
        const std::optional<integer> value = find_literal_value_.find_value(output);
        if (!value.has_value())
            return;
        wanted.push_back(value.value());
    }
    for (size_t known_size = 1; known_size <= size; ++known_size) {
        for (const term& known : top.bank[k_integer][known_size]) {
            std::vector<integer> values;
            for (const expr* value : known.values) {
                const std::optional<integer> number =
                    value == nullptr ? std::optional<integer>{} : find_literal_value_.find_value(value);
                if (!number.has_value())
                    break;
                values.push_back(number.value());
            }
            if (values.size() != wanted.size())
                continue;
            for (const uint32_t operation : {symbols_.add, symbols_.sub, symbols_.mul}) {
                const bool product = operation == symbols_.mul;
                for (const bool known_first : {true, false}) {
                    // out = A + B, A - B, B - A, A * B: the B each sample needs (any B where A and out are 0 for *)
                    signature_t needed;
                    bool free = false;
                    for (size_t probe = 0; probe < wanted.size(); ++probe) {
                        const integer& operand = values[probe];
                        const integer& output = wanted[probe];
                        if (product && operand == 0 && output == 0) {
                            needed.push_back(nullptr);
                            free = true;
                            continue;
                        }
                        const bool divides = operand != 0 && output % operand == 0;
                        if (product && !divides)
                            break;
                        const integer other = operation == symbols_.add ? integer(output - operand)
                                              : product                 ? integer(output / operand)
                                              : known_first             ? integer(operand - output)
                                                                        : integer(output + operand);
                        needed.push_back(make_literal_.make_literal(other));
                    }
                    if (needed.size() != wanted.size())
                        continue;
                    const auto seen = top.seen[k_integer].find(needed);
                    const bool seen_exactly = seen != top.seen[k_integer].end();
                    const expr* other = free           ? find_fitting_term(top, needed, size)
                                        : seen_exactly ? seen->second
                                                       : nullptr;
                    if (other == nullptr)
                        continue;
                    const std::vector<const expr*> args = known_first
                                                              ? std::vector<const expr*>{known.expression, other}
                                                              : std::vector<const expr*>{other, known.expression};
                    try_improve(make_functor_.make_functor(operation, args));
                    if (operation != symbols_.sub)
                        break;
                }
            }
        }
    }
}

// the smallest integer term of at most `size` nodes whose values are the needed ones wherever one is needed
PROG_ENUMERATOR_TEMPLATE const expr* PROG_ENUMERATOR::find_fitting_term(const context& top, const signature_t& needed,
                                                                        size_t size) const {
    for (size_t term_size = 1; term_size <= size; ++term_size) {
        for (const term& other : top.bank[k_integer][term_size]) {
            bool fits = true;
            for (size_t probe = 0; probe < needed.size() && fits; ++probe)
                fits = needed[probe] == nullptr || other.values[probe] == needed[probe];
            if (fits)
                return other.expression;
        }
    }
    return nullptr;
}

// a list read element by element, once the bodies are complete: map(f, L), zipwith(f, A, B) and scan(f, b, L) over
// small list terms, the body deduced from the examples the outputs give, searched among the bodies by evaluating them
// on those examples
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_element_wise(size_t size) {
    if (size != k_prog_max_unary_body_size)
        return;
    const context& top = contexts_[top_];
    std::vector<values_t> outputs;
    for (const expr* output : probe_outputs_) {
        const std::optional<values_t> elements = find_elements_.find_elements(output);
        if (!elements.has_value())
            return;
        outputs.push_back(elements.value());
    }
    std::vector<const term*> lists[k_types];
    for (const uint8_t type : {k_integers, k_lists, k_records})
        for (size_t list_size = 1; list_size <= k_prog_max_deduced_list_size; ++list_size)
            for (const term& list : top.bank[type][list_size])
                lists[type].push_back(&list);
    // map(f, L): out[i] = f(L[i])
    for (const uint8_t type : {k_integers, k_lists, k_records}) {
        const uint8_t element = type == k_integers ? k_integer : type == k_lists ? k_integers : k_record;
        const std::optional<size_t> production = find_production(symbols_.map, {element}, type);
        if (!production.has_value())
            continue;
        const auto child = children_.find(std::vector<size_t>{top_, production.value(), 0});
        if (child == children_.end())
            continue;
        for (const term* list : lists[type])
            deduce_map(*list, child->second, outputs);
    }
    // zipwith(f, A, B) and scan(f, b, L), by the first list
    const std::optional<size_t> zip = find_production(symbols_.zip_with, {k_integer, k_integer}, k_integers);
    const std::optional<size_t> scan = find_production(symbols_.scan, {k_integer, k_integer}, k_integers);
    const auto zip_child =
        zip.has_value() ? children_.find(std::vector<size_t>{top_, zip.value(), 0}) : children_.end();
    const auto scan_child =
        scan.has_value() ? children_.find(std::vector<size_t>{top_, scan.value(), 0}) : children_.end();
    const bool zips = zip_child != children_.end();
    const bool scans = scan_child != children_.end();
    for (const term* first : lists[k_integers]) {
        for (const term* second : lists[k_integers]) {
            if (!zips)
                break;
            deduce_zip_with(*first, *second, zip_child->second, outputs);
        }
        if (scans)
            deduce_scan(*first, scan_child->second, outputs);
    }
}

// map(f, L): out[i] = f(L[i]), f searched in the child context on every element of L at each probe
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_map(const term& list, size_t child,
                                                          const std::vector<values_t>& outputs) {
    const context& top = contexts_[top_];
    std::vector<values_t> envs;
    values_t wanted;
    bool aligned = true;
    for (size_t probe = 0; probe < top.envs.size() && aligned; ++probe) {
        const std::optional<values_t> elements =
            list.values[probe] == nullptr ? std::nullopt : find_elements_.find_elements(list.values[probe]);
        aligned = elements.has_value() && elements.value().size() == outputs[probe].size();
        for (size_t position = 0; aligned && position < outputs[probe].size(); ++position) {
            values_t env = top.envs[probe];
            env.push_back(elements.value()[position]);
            envs.push_back(env);
            wanted.push_back(outputs[probe][position]);
        }
    }
    if (!aligned || wanted.empty())
        return;
    const expr* body = find_body(child, k_integer, envs, wanted);
    if (body == nullptr)
        return;
    try_improve(make_functor_.make_functor(symbols_.map, {make_lambda_.make_lambda(1, body), list.expression}));
}

// zipwith(f, A, B): out[i] = f(A[i], B[i]), the outputs as long as the shorter list
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_zip_with(const term& first, const term& second, size_t child,
                                                               const std::vector<values_t>& outputs) {
    const context& top = contexts_[top_];
    std::vector<values_t> envs;
    values_t wanted;
    bool aligned = true;
    for (size_t probe = 0; probe < top.envs.size() && aligned; ++probe) {
        const std::optional<values_t> firsts =
            first.values[probe] == nullptr ? std::nullopt : find_elements_.find_elements(first.values[probe]);
        const std::optional<values_t> seconds =
            second.values[probe] == nullptr ? std::nullopt : find_elements_.find_elements(second.values[probe]);
        aligned = firsts.has_value() && seconds.has_value()
                  && std::min(firsts.value().size(), seconds.value().size()) == outputs[probe].size();
        for (size_t position = 0; aligned && position < outputs[probe].size(); ++position) {
            values_t env = top.envs[probe];
            env.push_back(firsts.value()[position]);
            env.push_back(seconds.value()[position]);
            envs.push_back(env);
            wanted.push_back(outputs[probe][position]);
        }
    }
    if (!aligned || wanted.empty())
        return;
    const expr* body = find_body(child, k_integer, envs, wanted);
    if (body == nullptr)
        return;
    try_improve(make_functor_.make_functor(symbols_.zip_with,
                                           {make_lambda_.make_lambda(2, body), first.expression, second.expression}));
}

// scan(f, b, L): out[i] = f(out[i-1], L[i]); the base a small integer term b with f(b, L[0]) = out[0] wherever the
// list is not empty
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::deduce_scan(const term& list, size_t child,
                                                           const std::vector<values_t>& outputs) {
    const context& top = contexts_[top_];
    std::vector<values_t> envs;
    values_t wanted;
    bool aligned = true;
    for (size_t probe = 0; probe < top.envs.size() && aligned; ++probe) {
        const std::optional<values_t> elements =
            list.values[probe] == nullptr ? std::nullopt : find_elements_.find_elements(list.values[probe]);
        aligned = elements.has_value() && elements.value().size() == outputs[probe].size();
        for (size_t position = 1; aligned && position < outputs[probe].size(); ++position) {
            values_t env = top.envs[probe];
            env.push_back(outputs[probe][position - 1]);
            env.push_back(elements.value()[position]);
            envs.push_back(env);
            wanted.push_back(outputs[probe][position]);
        }
    }
    if (!aligned || wanted.empty())
        return;
    const expr* body = find_body(child, k_integer, envs, wanted);
    if (body == nullptr)
        return;
    for (const expr* base : find_bases(top, k_integer))
        try_improve(
            make_functor_.make_functor(symbols_.scan, {make_lambda_.make_lambda(2, body), base, list.expression}));
}

PROG_ENUMERATOR_TEMPLATE std::optional<size_t> PROG_ENUMERATOR::find_production(
    uint32_t symbol, const std::vector<uint8_t>& parameters, uint8_t over) const {
    for (size_t production_index = 0; production_index < productions_.size(); ++production_index) {
        const production& candidate = productions_[production_index];
        const bool same = candidate.symbol == symbol && candidate.args[0].lambda
                          && candidate.args[0].parameters == parameters && candidate.args.back().type == over;
        if (same)
            return production_index;
    }
    return std::nullopt;
}

// the smallest body of this type in the child context that gives every wanted output at its environment
PROG_ENUMERATOR_TEMPLATE const expr* PROG_ENUMERATOR::find_body(
    size_t child, uint8_t type, const std::vector<values_t>& envs, const values_t& outputs) {
    const context& bodies = contexts_[child];
    for (size_t size = 1; size <= bodies.max_size; ++size) {
        for (const term& body : bodies.bank[type][size]) {
            bool matches = true;
            for (size_t example = 0; example < envs.size() && matches; ++example) {
                const std::optional<const expr*> value = interpret_.interpret(body.expression, envs[example], {});
                matches = value.has_value() && value.value() == outputs[example];
            }
            if (matches)
                return body.expression;
        }
    }
    return nullptr;
}

// a deduced program: kept when it reproduces every sample and is the smallest so far
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::try_improve(const expr* e) {
    const size_t nodes = measure_cost_.measure_cost(e);
    if (deduced_.has_value() && deduced_size_ <= nodes)
        return;
    // each probe checked as it is evaluated: most candidates miss the first
    const context& top = contexts_[top_];
    term candidate{.expression = e, .values = {}};
    for (size_t probe = 0; probe < top.envs.size(); ++probe) {
        const std::optional<const expr*> value = interpret_.interpret(e, top.envs[probe], {});
        const bool meets =
            value.has_value() && match_relation_.match(spec_.relation, value.value(), spec_.outputs[probe]);
        if (!meets)
            return;
        candidate.values.push_back(value.value());
    }
    if (!try_accept(candidate))
        return;
    deduced_ = e;
    deduced_size_ = nodes;
}

// whether a top term reproduces every sample: the probes' outputs (the first ones), then the rest by evaluation; in a
// hole, whether a frame filled with it meets the specification (the first that does is found)
PROG_ENUMERATOR_TEMPLATE bool PROG_ENUMERATOR::try_accept(const term& candidate) {
    for (const expr* frame : frames_) {
        const expr* filled = fill_frame(frame, candidate.expression);
        bool meets = true;
        for (size_t sample = 0; sample < spec_.envs.size() && meets; ++sample) {
            const std::optional<const expr*> value = interpret_.interpret(filled, spec_.envs[sample], {});
            meets = value.has_value() && match_relation_.match(spec_.relation, value.value(), spec_.outputs[sample]);
        }
        if (!meets)
            continue;
        found_ = filled;
        return true;
    }
    if (!frames_.empty())
        return false;
    const size_t probes = candidate.values.size();
    for (size_t probe = 0; probe < probes; ++probe) {
        const bool meets = candidate.values[probe] != nullptr
                           && match_relation_.match(spec_.relation, candidate.values[probe], spec_.outputs[probe]);
        if (!meets)
            return false;
    }
    for (size_t sample = probes; sample < spec_.envs.size(); ++sample) {
        const std::optional<const expr*> value = interpret_.interpret(candidate.expression, spec_.envs[sample], {});
        const bool meets =
            value.has_value() && match_relation_.match(spec_.relation, value.value(), spec_.outputs[sample]);
        if (!meets)
            return false;
    }
    return true;
}

// the frame with its hole (every occurrence) replaced by the content, which is built in the hole's scope
PROG_ENUMERATOR_TEMPLATE const expr* PROG_ENUMERATOR::fill_frame(const expr* frame, const expr* content) {
    if (frame == marker_)
        return content;
    const expr::functor* functor = std::get_if<expr::functor>(&frame->content);
    if (functor == nullptr || functor->args.empty())
        return frame;
    std::vector<const expr*> args;
    args.reserve(functor->args.size());
    for (const expr* arg : functor->args)
        args.push_back(fill_frame(arg, content));
    return make_functor_.make_functor(functor->id, args);
}

// integers and lists of integers are always available; the other types only where a variable has them (or a
// variable from which they come: records from a list of records)
PROG_ENUMERATOR_TEMPLATE bool PROG_ENUMERATOR::available(const context& scope, uint8_t type) const {
    if (type == k_integer || type == k_integers)
        return true;
    for (const uint8_t held : scope.types)
        if (held == type || (type == k_record && held == k_records))
            return true;
    return false;
}

// the values a lambda's parameters range over: the data's integers, lists and their suffixes, subtrees, records
PROG_ENUMERATOR_TEMPLATE void PROG_ENUMERATOR::collect_pools(const expr* value) {
    const uint8_t type = find_type(value);
    if (type == k_unknown)
        return;
    std::vector<const expr*>& pool = pools_[type];
    const size_t cap = type == k_integer ? k_max_integer_pool : k_max_pool;
    const bool fresh = pool.size() < cap && std::find(pool.begin(), pool.end(), value) == pool.end();
    if (fresh)
        pool.push_back(value);
    const expr::functor* functor = std::get_if<expr::functor>(&value->content);
    if (functor == nullptr)
        return;
    for (const expr* arg : functor->args)
        collect_pools(arg);
}

#undef PROG_ENUMERATOR
#undef PROG_ENUMERATOR_TEMPLATE

#endif
