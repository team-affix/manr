// List-program benchmark: samples of programs over integer lists (folds, maps, filters, some with a wrong label),
// under the best-first and MCTS list solvers. A problem is solved when the result is no larger than a known compact
// form (its cost is given, since programs do not parse). Every result is checked by evaluating it at every sample.
// Program problems start from a program instead of data (`parse_program`) and are reduced by the laws of list
// programs under best-first; a result is sound when it agrees with the program on every short list, once both have
// the problem's bindings for their holes.
//
//   list_bench [--fast] [--serial] [--full-inputs] [--write FILE] [--check FILE]
//
// --fast skips MCTS on the large data sets; --write saves the results, --check gates them against a baseline
// (bench/bench_gate.hpp).
// Problems are solved in parallel, one per thread; --serial solves them one at a time, for true timings. Notes print
// each input shortened (abbreviate_piecewise); --full-inputs prints every case, and the whole result.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "bench_gate.hpp"
#include "composition/list_fit_manifest.hpp"
#include "composition/list_fit_mcts_manifest.hpp"
#include "infrastructure/num_primality_finder.hpp"
#include "infrastructure/num_prime_store.hpp"
#include "infrastructure/num_sieve_extender.hpp"
#include "value_objects/list_sample.hpp"
#include "value_objects/poly_default_limits.hpp"
#include "value_objects/poly_fit_default_limits.hpp"

namespace {

using list_t = std::vector<integer>;

struct list_problem {
    std::string name;
    std::vector<std::vector<integer>> inputs;
    bool output_is_list;
    std::function<list_t(const list_t&)> program;
    std::vector<std::pair<size_t, int>> wrong_labels;  // sample index, offset added to its first output
    size_t target;
    std::string target_text;
    // extra samples holding holes, as text: `[4, ?1, -5, 7]` and its output `[4, 7]` (`[2]` for a scalar output)
    std::vector<std::pair<std::string, std::string>> holed;
};

struct outcome {
    std::string input;
    size_t cost;
    std::string best;
    double seconds;
    bool sound;
};

constexpr size_t k_rewrites = 3000;
constexpr size_t k_frontier = 20000;
constexpr size_t k_probing_depth = 12;
constexpr size_t k_simulations = 150;
constexpr double k_exploration = 0.4;
constexpr size_t k_large = 160;  // samples; --fast skips MCTS above this

// Every list of length at most `max_length` with elements in [low, high], shortest first.
std::vector<list_t> all_lists(int low, int high, size_t max_length) {
    std::vector<list_t> lists{{}};
    size_t begin = 0;
    for (size_t length = 1; length <= max_length; ++length) {
        const size_t end = lists.size();
        for (size_t index = begin; index < end; ++index)
            for (int head = low; head <= high; ++head) {
                list_t list{head};
                list.insert(list.end(), lists[index].begin(), lists[index].end());
                lists.push_back(list);
            }
        begin = end;
    }
    return lists;
}

// Every list of exactly `length` elements in [low, high]: no empty list and no tails.
std::vector<list_t> exact_lists(int low, int high, size_t length) {
    std::vector<list_t> lists;
    for (const list_t& list : all_lists(low, high, length))
        if (list.size() == length)
            lists.push_back(list);
    return lists;
}

// `count` lists with lengths in [min_length, max_length] and elements in [low, high], from a seeded generator.
std::vector<list_t> random_lists(size_t count, size_t min_length, size_t max_length, int low, int high,
                                 unsigned seed) {
    std::mt19937 rng{seed};
    std::vector<list_t> lists;
    for (size_t index = 0; index < count; ++index) {
        const size_t length = min_length + rng() % (max_length - min_length + 1);
        list_t list;
        for (size_t position = 0; position < length; ++position)
            list.push_back(low + static_cast<int>(rng() % static_cast<unsigned>(high - low + 1)));
        lists.push_back(list);
    }
    return lists;
}

// The lists and every suffix of each (down to the empty list), each once, shortest first.
std::vector<list_t> with_tails(const std::vector<list_t>& lists) {
    std::set<std::pair<size_t, list_t>> ordered;
    for (const list_t& list : lists)
        for (size_t start = 0; start <= list.size(); ++start)
            ordered.emplace(list.size() - start, list_t(list.begin() + start, list.end()));
    std::vector<list_t> suffixes;
    for (const auto& [length, suffix] : ordered)
        suffixes.push_back(suffix);
    return suffixes;
}

std::vector<list_sample> sample(const list_problem& p) {
    std::vector<list_sample> samples;
    for (const list_t& list : p.inputs)
        samples.push_back(list_sample{.input = list, .output = p.program(list), .output_is_list = p.output_is_list});
    for (const auto& [index, offset] : p.wrong_labels)
        samples[index].output[0] += offset;
    return samples;
}

// A list in text, `[4, ?1, -5, 7]`: literals and holes `?k`.
const expr* parse_list(list_fit_manifest& m, const std::string& text) {
    std::vector<const expr*> elements;
    std::istringstream in(text.substr(1, text.size() - 2));
    std::string item;
    while (std::getline(in, item, ',')) {
        const size_t first = item.find_first_not_of(' ');
        if (first == std::string::npos)
            continue;
        item = item.substr(first);
        elements.push_back(item[0] == '?' ? m.kernel_.exprs_.make_var(static_cast<uint32_t>(std::stoi(item.substr(1))))
                                          : m.kernel_.literal_maker_.make_literal(std::stoi(item)));
    }
    return m.rule_set_.list_maker_.make_list(elements);
}

// The problem's samples as data points, plus its samples holding holes.
std::vector<pw_data_point> find_points(list_fit_manifest& m, const list_problem& p,
                                       const std::vector<list_sample>& samples) {
    std::vector<pw_data_point> points = m.rule_set_.converter_.convert(samples);
    for (const auto& [input, output] : p.holed) {
        const expr* listed = parse_list(m, output);
        const expr* value = p.output_is_list ? listed : std::get<expr::functor>(listed->content).args[0];
        points.push_back(pw_data_point{.input = parse_list(m, input), .output = value});
    }
    return points;
}

// Sound when the result reproduces every sample; at an input holding holes, once they are filled with 0 or with 1.
template<typename Manifest>
bool reproduces_holed(Manifest& m, const expr* best, const pw_data_point& point) {
    for (const int filler : {0, 1}) {
        std::map<uint32_t, const expr*> filled;
        for (uint32_t hole = 0; hole < 10; ++hole)
            filled.emplace(hole, m.kernel_.literal_maker_.make_literal(filler));
        const expr* input = m.rule_set_.piecewise_.substituter_.substitute_holes(point.input, filled);
        const std::optional<const expr*> value = m.rule_set_.pw_evaluator_.evaluate_at(best, input);
        if (value.has_value() && value.value() == point.output)
            return true;
    }
    return false;
}

template<typename Manifest>
outcome finish(Manifest& m, const std::vector<list_sample>& samples, std::chrono::steady_clock::time_point start) {
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const expr* best = m.record_.best();
    bool sound = true;
    for (const pw_data_point& point : m.rule_set_.converter_.convert(samples)) {
        const std::optional<const expr*> value = m.rule_set_.pw_evaluator_.evaluate_at(best, point.input);
        sound = sound && value.has_value() && value.value() == point.output;
    }
    std::ostringstream os;
    m.kernel_.printer_.print(os, best);
    return outcome{.input = "", .cost = m.record_.best_cost(), .best = os.str(), .seconds = seconds, .sound = sound};
}

outcome run_best_first(const std::vector<list_sample>& samples) {
    const auto start = std::chrono::steady_clock::now();
    list_fit_manifest m{samples, k_poly_default_limits, k_poly_fit_default_limits, k_frontier};
    std::ostringstream input;
    m.kernel_.printer_.print(input, m.rule_set_.initial_);
    while (m.record_.steps() < k_rewrites && m.expander_.expand()) {}
    outcome reached = finish(m, samples, start);
    reached.input = input.str();
    return reached;
}

// A problem with samples holding holes starts from its own piecewise, with a search of its own.
outcome run_holed(const list_problem& p, const std::vector<list_sample>& samples) {
    const auto start = std::chrono::steady_clock::now();
    list_fit_manifest m{samples, k_poly_default_limits, k_poly_fit_default_limits, k_frontier};
    const std::vector<pw_data_point> points = find_points(m, p, samples);
    const expr* initial = m.rule_set_.piecewise_.builder_.build(points, 0);
    search_record record{};
    list_fit_manifest::expander_t expander{m.rule_set_.rules_, m.kernel_.cost_measurer_, record, record, record, record, record,
        initial, k_frontier};
    while (record.steps() < k_rewrites && expander.expand()) {}
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    bool sound = true;
    for (const pw_data_point& point : points)
        sound = sound && reproduces_holed(m, record.best(), point);
    std::ostringstream input;
    std::ostringstream os;
    m.kernel_.printer_.print(input, initial);
    m.kernel_.printer_.print(os, record.best());
    return outcome{.input = input.str(), .cost = record.best_cost(), .best = os.str(), .seconds = seconds,
                   .sound = sound};
}

outcome run_mcts(const std::vector<list_sample>& samples) {
    const auto start = std::chrono::steady_clock::now();
    list_fit_mcts_manifest m{samples, k_poly_default_limits, k_poly_fit_default_limits, k_probing_depth,
                             k_simulations, k_exploration, 1};
    while (m.simulator_.simulate()) {}
    return finish(m, samples, start);
}

std::string cell(const outcome& o, size_t target) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%5zu%s %6.2fs", o.cost, !o.sound ? "!" : o.cost <= target ? "*" : " ",
                  o.seconds);
    return buffer;
}

list_t fold_right(const list_t& list, integer base, const std::function<integer(integer, integer)>& step) {
    integer accumulated = base;
    for (auto element = list.rbegin(); element != list.rend(); ++element)
        accumulated = step(*element, accumulated);
    return {accumulated};
}

list_t map_each(const list_t& list, const std::function<integer(integer)>& f) {
    list_t result;
    for (const integer& value : list)
        result.push_back(f(value));
    return result;
}

list_t keep(const list_t& list, const std::function<bool(integer)>& condition) {
    list_t result;
    for (const integer& value : list)
        if (condition(value))
            result.push_back(value);
    return result;
}

list_t sum(const list_t& list) {
    return fold_right(list, 0, [](integer h, integer acc) { return h + acc; });
}

// one problem under both solvers
// A list program as text: `name(a, b, ...)` is a functor over its arguments, anything else polynomial text.
const expr* parse_program(list_fit_manifest& m, const std::string& text) {
    const size_t first = text.find_first_not_of(' ');
    const size_t last = text.find_last_not_of(' ');
    const std::string trimmed = text.substr(first, last - first + 1);
    const size_t open = trimmed.find('(');
    const bool named = open != std::string::npos && open > 0 && trimmed.back() == ')'
                       && trimmed.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == open;
    if (!named)
        return m.kernel_.parser_.parse(trimmed);
    std::vector<const expr*> args;
    int depth = 0;
    size_t start = open + 1;
    for (size_t at = open + 1; at + 1 < trimmed.size(); ++at) {
        depth += trimmed[at] == '(' ? 1 : trimmed[at] == ')' ? -1 : 0;
        if (depth != 0 || trimmed[at] != ',')
            continue;
        args.push_back(parse_program(m, trimmed.substr(start, at - start)));
        start = at + 1;
    }
    args.push_back(parse_program(m, trimmed.substr(start, trimmed.size() - 1 - start)));
    return m.kernel_.exprs_.make_functor(m.kernel_.symbols_.intern_symbol(trimmed.substr(0, open)), args);
}

// a program to reduce, with the bindings of its holes that witness the target
struct program_problem {
    std::string name;
    std::string text;
    std::vector<std::pair<uint32_t, std::string>> bindings;
    size_t target;
    std::string target_text;
};

outcome run_program(const program_problem& p) {
    const auto start = std::chrono::steady_clock::now();
    list_fit_manifest m{{}, k_poly_default_limits, k_poly_fit_default_limits, k_frontier};
    const expr* initial = parse_program(m, p.text);
    search_record record{};
    list_fit_manifest::expander_t expander{m.rule_set_.rules_, m.kernel_.cost_measurer_, record, record, record, record, record,
        initial, k_frontier};
    while (record.steps() < k_rewrites && expander.expand()) {}
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::map<uint32_t, const expr*> bindings;
    for (const auto& [hole, text] : p.bindings)
        bindings.emplace(hole, parse_program(m, text));
    // helpers (`let`, `app`) are beta-reduced away before evaluating
    const expr* bound_input = m.rule_set_.piecewise_.substituter_.substitute_holes(initial, bindings);
    const std::optional<const expr*> reduced = m.rule_set_.reducer_.reduce(record.best());
    const expr* bound_best = m.rule_set_.piecewise_.substituter_.substitute_holes(
        reduced.has_value() ? reduced.value() : record.best(), bindings);
    std::vector<list_sample> lists;
    for (const list_t& list : all_lists(-3, 3, 3))
        lists.push_back(list_sample{.input = list, .output = list, .output_is_list = true});
    // a program of two inputs (`lams(2, ..)`) is checked on pairs of lists
    const expr::functor* top = std::get_if<expr::functor>(&initial->content);
    const bool pairs = top != nullptr && top->id == m.rule_set_.abs_symbols_.lambdas;
    const std::vector<pw_data_point> points = m.rule_set_.converter_.convert(lists);
    bool sound = true;
    for (size_t index = 0; index < points.size(); ++index) {
        const expr* input = pairs ? m.kernel_.exprs_.make_functor(m.rule_set_.point_symbol_,
                                                                  {points[index].input,
                                                                   points[(index * 7 + 3) % points.size()].input})
                                  : points[index].input;
        const std::optional<const expr*> expected = m.rule_set_.pw_evaluator_.evaluate_at(bound_input, input);
        const std::optional<const expr*> value = m.rule_set_.pw_evaluator_.evaluate_at(bound_best, input);
        sound = sound && expected.has_value() && value.has_value() && value.value() == expected.value();
    }
    std::ostringstream input;
    std::ostringstream os;
    m.kernel_.printer_.print(input, initial);
    m.kernel_.printer_.print(os, record.best());
    return outcome{.input = input.str(), .cost = record.best_cost(), .best = os.str(), .seconds = seconds,
                   .sound = sound};
}

struct solved {
    size_t points;
    bool skip_mcts;
    outcome best_first;
    outcome mcts;
};

solved solve(const list_problem& p, bool fast) {
    const std::vector<list_sample> samples = sample(p);
    const bool skip_mcts = (fast && samples.size() > k_large) || !p.holed.empty();
    const outcome skipped{.input = "", .cost = 0, .best = "(skipped)", .seconds = 0, .sound = true};
    const outcome best_first = p.holed.empty() ? run_best_first(samples) : run_holed(p, samples);
    return solved{.points = samples.size(), .skip_mcts = skip_mcts, .best_first = best_first,
                  .mcts = skip_mcts ? skipped : run_mcts(samples)};
}

// The total of an invoice: each item's price plus a fee of 2.
list_t invoice_total(const list_t& list) {
    return fold_right(list, 0, [](integer h, integer acc) { return h + 2 + acc; });
}

// The primes of a list, in order.
list_t keep_primes(const list_t& list) {
    num_prime_store store{k_num_default_max_value};
    num_sieve_extender<num_prime_store> extender{store};
    num_primality_finder<num_prime_store, num_prime_store, num_sieve_extender<num_prime_store>, num_prime_store>
        primality_finder{store, store, extender, store};
    list_t kept;
    for (const integer& value : list)
        if (primality_finder.find_primality(value).value())
            kept.push_back(value);
    return kept;
}

// Whether a value is prime.
bool is_prime_value(const integer& value) {
    return !keep_primes(list_t{value}).empty();
}

}

int main(int argc, char** argv) {
    const bench_options options = parse_bench_options(argc, argv);
    const std::vector<list_problem> problems{
        {"sum", all_lists(-2, 2, 3), false, sum, {}, 9, "lam(fold(lam(lam(#0 + #1)), 0, #0))", {}},
        {"length", all_lists(-2, 2, 3), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer, integer acc) { return acc + 1; }); }, {}, 9,
         "lam(fold(lam(lam(#1 + 1)), 0, #0))", {}},
        {"product", all_lists(-2, 2, 3), false,
         [](const list_t& l) { return fold_right(l, 1, [](integer h, integer acc) { return h * acc; }); }, {}, 9,
         "lam(fold(lam(lam(#0 * #1)), 1, #0))", {}},
        {"sum of squares", all_lists(-2, 2, 3), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h * h + acc; }); }, {}, 11,
         "lam(fold(lam(lam(#0^2 + #1)), 0, #0))", {}},
        {"alternating sum", all_lists(-2, 2, 3), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h - acc; }); }, {}, 9,
         "lam(fold(lam(lam(#0 - #1)), 0, #0))", {}},
        {"digits", all_lists(0, 3, 3), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return 10 * acc + h; }); }, {}, 11,
         "lam(fold(lam(lam(10 * #1 + #0)), 0, #0))", {}},
        {"sum with wrong label", all_lists(-2, 2, 3), false, sum, {{7, 10}}, 17, "pw(case(cons(-1, cons(-2, nil)), 7), lam(fold(lam(lam(#0 + #1)), 0, #0)))", {}},
        {"sum 781", all_lists(-2, 2, 4), false, sum, {}, 9, "lam(fold(lam(lam(#0 + #1)), 0, #0))", {}},
        {"map square", all_lists(-2, 2, 3), true, [](const list_t& l) { return map_each(l, [](integer e) { return e * e; }); },
         {}, 7, "lam(map(lam(#0^2), #0))", {}},
        {"map affine", all_lists(-2, 2, 3), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return 2 * e + 1; }); }, {}, 9, "lam(map(lam(2 * #0 + 1), #0))", {}},
        {"map absolute value", all_lists(-3, 3, 2), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return e < 0 ? integer(-e) : e; }); }, {}, 13,
         "lam(map(lam(pw(when(lt(#0, 1), -1 * #0), #0)), #0))", {}},
        {"map with wrong label", all_lists(-2, 2, 3), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return e * e; }); }, {{3, 5}}, 15,
         "pw(case(cons(0, nil), cons(5, nil)), lam(map(lam(#0^2), #0)))", {}},
        {"filter positives", all_lists(-2, 2, 3), true, [](const list_t& l) { return keep(l, [](integer e) { return e > 0; }); },
         {}, 7, "lam(filter(lam(lt(0, #0)), #0))", {}},
        {"filter below one", all_lists(-2, 2, 3), true, [](const list_t& l) { return keep(l, [](integer e) { return e < 1; }); },
         {}, 7, "lam(filter(lam(lt(#0, 1)), #0))", {}},
        // reduce request #14, and similar filters by primality: the kept and removed values go to the condition domain
        {"#14 primes of a list", random_lists(30, 2, 8, 0, 40, 61), true, keep_primes, {}, 7,
         "lam(filter(lam(is_prime(#0)), #0))", {}},
        {"primes of longer lists", random_lists(20, 10, 20, -20, 100, 7), true, keep_primes, {}, 6,
         "lam(filter(lam(is_prime(#0)), #0))", {}},
        {"primes of a list, wrong label", random_lists(30, 2, 8, 0, 40, 61), true, keep_primes, {{4, 1}}, 24,
         "one case + lam(filter(lam(is_prime(#0)), #0))", {}},
        // long lists: 20 to 40 elements, values up to 50 in size; folds get every list's tails, maps and filters none
        {"long sum", with_tails(random_lists(12, 20, 40, -50, 50, 1)), false, sum, {}, 9, "lam(fold(lam(lam(#0 + #1)), 0, #0))", {}},
        {"long length", with_tails(random_lists(12, 20, 40, -50, 50, 6)), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer, integer acc) { return acc + 1; }); }, {}, 9,
         "lam(fold(lam(lam(#1 + 1)), 0, #0))", {}},
        {"long sum of squares", with_tails(random_lists(12, 20, 40, -50, 50, 5)), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h * h + acc; }); }, {}, 11,
         "lam(fold(lam(lam(#0^2 + #1)), 0, #0))", {}},
        {"long product", with_tails(random_lists(12, 20, 40, -9, 9, 2)), false,
         [](const list_t& l) { return fold_right(l, 1, [](integer h, integer acc) { return h * acc; }); }, {}, 9,
         "lam(fold(lam(lam(#0 * #1)), 1, #0))", {}},
        {"long sum with wrong label", with_tails(random_lists(12, 20, 40, -50, 50, 1)), false, sum, {{3, 100}}, 15,
         "pw(case(cons(v, nil), v + 100), lam(fold(lam(lam(#0 + #1)), 0, #0)))", {}},
        {"long map", random_lists(30, 20, 40, -50, 50, 3), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return 2 * e * e - 3; }); }, {}, 11,
         "lam(map(lam(2 * #0^2 - 3), #0))", {}},
        {"long map absolute value", random_lists(30, 20, 40, -50, 50, 7), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return e < 0 ? integer(-e) : e; }); }, {}, 13,
         "lam(map(lam(pw(when(lt(#0, 1), -1 * #0), #0)), #0))", {}},
        {"long filter", random_lists(30, 20, 40, -50, 50, 4), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e < 17; }); }, {}, 7, "lam(filter(lam(lt(#0, 17)), #0))", {}},
        {"maximum", all_lists(0, 3, 3), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h < acc ? acc : h; }); },
         {}, 13, "lam(fold(lam(lam(pw(when(lt(#1, #0), #0), #1))), 0, #0))", {}},
        {"sum without tails", exact_lists(-2, 2, 3), false, sum, {}, 9, "lam(fold(lam(lam(#0 + #1)), 0, #0))", {}},
        {"long sum without tails", random_lists(40, 20, 40, -50, 50, 8), false, sum, {}, 9,
         "lam(fold(lam(lam(#0 + #1)), 0, #0))", {}},
        {"long minimum without tails", random_lists(30, 20, 40, -50, 50, 14), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h < acc ? h : acc; }); },
         {}, 13, "lam(fold(lam(lam(pw(when(lt(#0, #1), #0), #1))), 0, #0))", {}},
        {"long maximum with wrong label", random_lists(30, 20, 40, -50, 50, 15), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h < acc ? acc : h; }); },
         {{4, 100}}, 63, "pw(case(cons(v, ...), w), lam(fold(lam(lam(pw(when(lt(#1, #0), #0), #1))), 0, #0)))", {}},
        {"product without tails", random_lists(30, 5, 10, -5, 5, 16), false,
         [](const list_t& l) { return fold_right(l, 1, [](integer h, integer acc) { return h * acc; }); }, {}, 9,
         "lam(fold(lam(lam(#0 * #1)), 1, #0))", {}},
        {"long product with wrong label", with_tails(random_lists(12, 20, 40, -9, 9, 2)), false,
         [](const list_t& l) { return fold_right(l, 1, [](integer h, integer acc) { return h * acc; }); }, {{5, 1}}, 15,
         "pw(case(cons(0, nil), 1), lam(fold(lam(lam(#0 * #1)), 1, #0)))", {}},
        {"long count without tails", random_lists(30, 20, 40, -50, 50, 17), false,
         [](const list_t& l) {
             return fold_right(l, 0, [](integer h, integer acc) { return integer(10) < h ? acc + 1 : acc; });
         },
         {}, 15, "lam(fold(lam(lam(pw(when(lt(10, #0), #1 + 1), #1))), 0, #0))", {}},
        {"squares of positives", random_lists(30, 2, 6, -9, 9, 28), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > 0; }), [](integer e) { return e * e; }); },
         {}, 12, "lam(map(lam(#0^2), filter(lam(lt(0, #0)), #0)))", {}},
        // reduce request #4, and similar sums of an inner function (counts on any condition) for the sum fold reading
        {"#4 count of evens", random_lists(30, 2, 8, -9, 9, 34), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h % 2 == 0 ? acc + 1 : acc; }); },
         {}, 18, "lam(fold(lam(lam(pw(when(eq(mod(#0, 2), 0), #1 + 1), #1))), 0, #0))", {}},
        {"count of multiples of 3", random_lists(30, 2, 8, -9, 9, 47), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h % 3 == 0 ? acc + 1 : acc; }); },
         {}, 17, "lam(fold(lam(lam(pw(when(eq(mod(#0, 3), 0), 1 + #1), #1))), 0, #0))", {}},
        {"sum of the evens", random_lists(30, 2, 8, -9, 9, 49), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h % 2 == 0 ? acc + h : acc; }); },
         {}, 17, "lam(fold(lam(lam(pw(when(eq(mod(#0, 2), 0), #0 + #1), #1))), 0, #0))", {}},
        {"sum of absolute values (open)", random_lists(30, 2, 8, -9, 9, 50), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return integer(acc + abs(h)); }); },
         {}, 17, "lam(fold(lam(lam(pw(when(lt(#0, 1), #1 - #0), #0 + #1))), 0, #0))", {}},
        {"count of evens, long (open)", random_lists(30, 20, 40, -50, 50, 48), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h % 2 == 0 ? acc + 1 : acc; }); },
         {}, 18, "lam(fold(lam(lam(pw(when(eq(mod(#0, 2), 0), #1 + 1), #1))), 0, #0))", {}},
        // reduce request #5, and similar folds that build lists, for the listed fold detector
        {"#5 reverse", random_lists(30, 0, 6, -9, 9, 35), true,
         [](const list_t& l) { return list_t(l.rbegin(), l.rend()); },
         {}, 3, "lam(reverse(#0))", {}},
        {"duplicate each element", random_lists(30, 0, 6, -9, 9, 51), true,
         [](const list_t& l) {
             list_t result;
             for (const integer& value : l) {
                 result.push_back(value);
                 result.push_back(value);
             }
             return result;
         },
         {}, 11, "lam(fold(lam(lam(cons(#0, cons(#0, #1)))), nil, #0))", {}},
        {"reverse with each element twice", random_lists(30, 0, 6, -9, 9, 52), true,
         [](const list_t& l) {
             list_t result;
             for (auto value = l.rbegin(); value != l.rend(); ++value) {
                 result.push_back(*value);
                 result.push_back(*value);
             }
             return result;
         },
         {}, 13, "lam(fold(lam(lam(append(#1, cons(#0, cons(#0, nil))))), nil, #0))", {}},
        {"reverse, wrong label", random_lists(30, 0, 6, -9, 9, 53), true,
         [](const list_t& l) { return list_t(l.rbegin(), l.rend()); },
         {{3, 1}}, 19, "pw(case(cons(1, cons(-4, cons(9, nil))), cons(10, cons(-4, cons(1, nil)))), lam(reverse(#0)))", {}},
        // reduce request #1, and similar long compositions for the signature reading of a map over a filter
        {"#1 long map over filter", random_lists(30, 20, 40, -50, 50, 31), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e < 17; }), [](integer e) { return 2 * e + 1; }); },
         {}, 14, "lam(map(lam(2 * #0 + 1), filter(lam(lt(#0, 17)), #0)))", {}},
        {"long squares of positives", random_lists(30, 20, 40, -50, 50, 45), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > 0; }), [](integer e) { return e * e; }); },
         {}, 12, "lam(map(lam(#0^2), filter(lam(lt(0, #0)), #0)))", {}},
        {"long map over filter above", random_lists(30, 20, 40, -50, 50, 46), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > -10; }), [](integer e) { return 3 * e - 2; }); },
         {}, 14, "lam(map(lam(3 * #0 - 2), filter(lam(lt(-10, #0)), #0)))", {}},
        // reduce requests #2 and #3, and similar problems for the generic selection and factor folds
        {"#2 largest square", random_lists(30, 2, 6, -9, 9, 32), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return acc < h * h ? h * h : acc; }); },
         {}, 17, "lam(fold(lam(lam(pw(when(lt(#1, #0^2), #0^2), #1))), 0, #0))", {}},
        {"#3 product of squares", random_lists(30, 2, 6, -4, 4, 33), false,
         [](const list_t& l) { return fold_right(l, 1, [](integer h, integer acc) { return integer(h * h * acc); }); }, {}, 11,
         "lam(fold(lam(lam(#0^2 * #1)), 1, #0))", {}},
        {"largest absolute value (open)", random_lists(30, 2, 6, -9, 9, 42), false,
         [](const list_t& l) {
             return fold_right(l, 0, [](integer h, integer acc) { return acc < abs(h) ? integer(abs(h)) : acc; });
         },
         {}, 29, "lam(fold(lam(lam(pw(when(lt(#1, |#0|), |#0|), #1))), 0, #0), |#0| as pw(when(lt(#0, 1), -1 * #0), #0))", {}},
        {"smallest of 2h + 1", random_lists(30, 2, 6, -9, 9, 37), false,
         [](const list_t& l) {
             return fold_right(l, 100, [](integer h, integer acc) { return 2 * h + 1 < acc ? integer(2 * h + 1) : acc; });
         },
         {}, 21, "lam(fold(lam(lam(pw(when(lt(2 * #0 + 1, #1), 2 * #0 + 1), #1))), 7, #0))", {}},
        {"product of h^2 + 1", random_lists(30, 1, 5, -3, 3, 43), false,
         [](const list_t& l) { return fold_right(l, 3, [](integer h, integer acc) { return integer((h * h + 1) * acc); }); }, {},
         13, "lam(fold(lam(lam((#0^2 + 1) * #1)), 3, #0))", {}},
        {"long largest square (open)", random_lists(30, 20, 40, -50, 50, 44), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return acc < h * h ? h * h : acc; }); },
         {}, 17, "lam(fold(lam(lam(pw(when(lt(#1, #0^2), #0^2), #1))), 0, #0))", {}},
        // open: no solver reaches the target yet; kept so the gate reports when one does
        {"squares of positives (open)", all_lists(-2, 2, 3), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > 0; }), [](integer e) { return e * e; }); },
         {}, 12, "lam(map(lam(#0^2), filter(lam(lt(0, #0)), #0)))", {}},
        // showcase (docs/showcase.md): realistic list programs, and variants measuring how far each generalizes
        {"showcase: invoice total, fee 2 per item", with_tails(random_lists(10, 3, 8, 1, 50, 71)), false, invoice_total,
         {}, 11, "lam(fold(lam(lam(#0 + 2 + #1)), 0, #0))", {}},
        {"showcase: invoice total, no tails", random_lists(30, 3, 8, 1, 50, 72), false, invoice_total, {}, 11,
         "lam(fold(lam(lam(#0 + 2 + #1)), 0, #0))", {}},
        {"showcase: prices in cents", random_lists(30, 1, 8, 1, 99, 73), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return 100 * e; }); }, {}, 7,
         "lam(map(lam(100 * #0), #0))", {}},
        {"prime order IDs", random_lists(25, 10, 30, 0, 200, 74), true, keep_primes, {}, 6,
         "lam(filter(lam(is_prime(#0)), #0))", {}},
        {"prime order IDs, a typo", random_lists(25, 10, 30, 0, 200, 74), true, keep_primes, {{3, 1}}, 78,
         "one case + the filter", {}},
        {"highest score", random_lists(30, 3, 10, 0, 100, 75), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return h < acc ? acc : h; }); },
         {}, 13, "lam(fold(lam(lam(pw(when(lt(#1, #0), #0), #1))), 0, #0))", {}},
        {"passing grades counted", random_lists(30, 3, 10, 0, 100, 76), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return integer(49) < h ? acc + 1 : acc; }); },
         {}, 15, "lam(fold(lam(lam(pw(when(lt(49, #0), #1 + 1), #1))), 0, #0))", {}},
        {"playlist reversed", random_lists(30, 0, 12, 1, 500, 77), true,
         [](const list_t& l) { return list_t(l.rbegin(), l.rend()); }, {}, 3, "lam(reverse(#0))", {}},
        {"squared positive readings", random_lists(30, 3, 10, -20, 20, 78), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > 0; }), [](integer e) { return e * e; }); },
         {}, 12, "lam(map(lam(#0^2), filter(lam(lt(0, #0)), #0)))", {}},
        {"showcase: invoice total with 5 shipping", random_lists(30, 3, 8, 1, 50, 79), false,
         [](const list_t& l) { return fold_right(l, 5, [](integer h, integer acc) { return h + 2 + acc; }); }, {}, 11,
         "lam(fold(lam(lam(#0 + 2 + #1)), 5, #0))", {}},
        {"showcase: discounted positive prices", random_lists(30, 3, 10, -20, 60, 81), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > 0; }), [](integer e) { return 3 * e - 1; }); },
         {}, 14, "lam(map(lam(3 * #0 - 1), filter(lam(lt(0, #0)), #0)))", {}},
        {"showcase: cubic map after a threshold filter", random_lists(30, 3, 10, 0, 30, 82), true,
         [](const list_t& l) { return map_each(keep(l, [](integer e) { return e > 10; }), [](integer e) { return e * e * e - e; }); },
         {}, 14, "lam(map(lam(#0^3 - #0), filter(lam(lt(10, #0)), #0)))", {}},
        {"showcase: maximum of 2x + 1", random_lists(30, 3, 10, -20, 20, 84), false,
         [](const list_t& l) { return fold_right(l, -100, [](integer h, integer acc) { return 2 * h + 1 < acc ? acc : 2 * h + 1; }); },
         {}, 21, "lam(fold(lam(lam(pw(when(lt(#1, 2*#0 + 1), 2*#0 + 1), #1))), 0, #0))", {}},
        // filters by Boolean combinations of element predicates (thresholds, residues, primality)
        {"filter odd primes", random_lists(30, 3, 10, 0, 60, 90), true,
         [](const list_t& l) { return keep(keep_primes(l), [](integer e) { return e % 2 != 0; }); }, {}, 10,
         "lam(filter(lam(and(is_prime(#0), eq(mod(#0, 2), 1))), #0))", {}},
        {"filter evens above 10", random_lists(30, 3, 10, 0, 30, 91), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e % 2 == 0 && e > 10; }); }, {}, 13,
         "lam(filter(lam(and(eq(mod(#0, 2), 0), lt(10, #0))), #0))", {}},
        {"filter primes or below 5", random_lists(30, 3, 10, 0, 40, 92), true,
         [](const list_t& l) {
             list_t kept;
             for (const integer& value : l)
                 if (value < 5 || !keep_primes(list_t{value}).empty())
                     kept.push_back(value);
             return kept;
         },
         {}, 10, "lam(filter(lam(or(is_prime(#0), lt(#0, 5))), #0))", {}},
        {"filter nonzero", random_lists(30, 3, 10, -9, 9, 93), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e != 0; }); }, {}, 11,
         "lam(filter(lam(or(lt(#0, 0), lt(0, #0))), #0))", {}},
        {"filter not multiples of 3", random_lists(30, 3, 10, -20, 20, 94), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e % 3 != 0; }); }, {}, 10,
         "lam(filter(lam(not(eq(mod(#0, 3), 0))), #0))", {}},
        // filters by Boolean functions of three or more predicates: separating atoms, then logic fitting over them
        {"filter large primes or small values", random_lists(30, 4, 12, 0, 60, 95), true,
         [](const list_t& l) { return keep(l, [](integer e) { return (is_prime_value(e) && e > 20) || e < 5; }); }, {},
         15, "lam(filter(lam(or(and(is_prime(#0), lt(20, #0)), lt(#0, 5))), #0))", {}},
        {"filter evens, or primes above 10", random_lists(30, 4, 12, 0, 60, 96), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e % 2 == 0 || (is_prime_value(e) && e > 10); }); },
         {}, 16, "lam(filter(lam(or(eq(mod(#0, 2), 0), and(is_prime(#0), lt(10, #0)))), #0))", {}},
        {"filter by majority of three predicates", random_lists(30, 4, 12, 0, 60, 97), true,
         [](const list_t& l) {
             return keep(l, [](integer e) { return (e % 2 == 0) + (e > 30) + is_prime_value(e) >= 2; });
         },
         {}, 15, "lam(filter(lam(maj(eq(mod(#0, 2), 0), lt(30, #0), is_prime(#0))), #0))", {}},
        {"filter by xor of three predicates", random_lists(30, 4, 12, 0, 60, 98), true,
         [](const list_t& l) { return keep(l, [](integer e) { return ((e % 3 == 0) != (e > 25)) != is_prime_value(e); }); },
         {}, 16, "lam(filter(lam(xor(xor(eq(mod(#0, 3), 0), lt(25, #0)), is_prime(#0))), #0))", {}},
        // general conditions inside other readings: map after a filter, sums and counts over a condition
        {"squares of the primes", random_lists(30, 3, 10, 0, 40, 85), true,
         [](const list_t& l) { return map_each(keep_primes(l), [](integer e) { return e * e; }); }, {}, 11,
         "lam(map(lam(#0^2), filter(lam(is_prime(#0)), #0)))", {}},
        {"sum of the primes", random_lists(40, 3, 10, 0, 20, 80), false, [](const list_t& l) { return sum(keep_primes(l)); },
         {}, 14, "lam(fold(lam(lam(pw(when(is_prime(#0), #0 + #1), #1))), 0, #0))", {}},
        {"count of the primes", random_lists(40, 3, 10, 0, 20, 99), false,
         [](const list_t& l) { return fold_right(keep_primes(l), 0, [](integer, integer acc) { return acc + 1; }); }, {},
         14, "lam(fold(lam(lam(pw(when(is_prime(#0), #1 + 1), #1))), 0, #0))", {}},
        {"sum of the squares above a threshold", random_lists(40, 3, 10, 0, 20, 83), false,
         [](const list_t& l) { return fold_right(l, 0, [](integer h, integer acc) { return integer(10) < h ? h * h + acc : acc; }); },
         {}, 17, "lam(fold(lam(lam(pw(when(lt(10, #0), #0^2 + #1), #1))), 0, #0))", {}},
        {"sum of the odd primes", random_lists(40, 3, 10, 0, 20, 100), false,
         [](const list_t& l) { return sum(keep(keep_primes(l), [](integer e) { return e % 2 != 0; })); }, {}, 18,
         "lam(fold(lam(lam(pw(when(and(is_prime(#0), lt(2, #0)), #0 + #1), #1))), 0, #0))", {}},
        // maps whose element function is a guarded value pw(when(c, v), d), c any condition
        {"map primes to their squares, others to 0", random_lists(30, 3, 10, 0, 30, 101), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return is_prime_value(e) ? integer(e * e) : integer(0); }); },
         {}, 12, "lam(map(lam(pw(when(is_prime(#0), #0^2), 0)), #0))", {}},
        {"map evens to 1, others to -1", random_lists(30, 3, 10, -20, 20, 102), true,
         [](const list_t& l) { return map_each(l, [](integer e) { return e % 2 == 0 ? integer(1) : integer(-1); }); }, {},
         13, "lam(map(lam(pw(when(eq(mod(#0, 2), 0), 1), -1)), #0))", {}},
        {"map odd primes to 1, others kept", random_lists(30, 3, 10, 0, 30, 103), true,
         [](const list_t& l) {
             return map_each(l, [](integer e) { return is_prime_value(e) && e % 2 != 0 ? integer(1) : e; });
         },
         {}, 14, "lam(map(lam(pw(when(and(is_prime(#0), lt(2, #0)), 1), #0)), #0))", {}},
        // reduce request #36: an input list holding a hole the program stops at, bound so the program reproduces it
        {"#36 keep the positives, an input holding ?1", all_lists(-2, 2, 3), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e > 0; }); }, {}, 7,
         "lam(filter(lam(lt(0, #0)), #0)), ?1 = 0", {{"[4, ?1, -5, 7]", "[4, 7]"}}},
        {"keep the evens, an input holding ?1", all_lists(-3, 3, 3), true,
         [](const list_t& l) { return keep(l, [](integer e) { return e % 2 == 0; }); }, {}, 9,
         "lam(filter(lam(eq(mod(#0, 2), 0)), #0)), ?1 = 1", {{"[2, ?1, 4]", "[2, 4]"}}},
        {"count of positives, an input holding ?1", all_lists(-2, 2, 3), false,
         [](const list_t& l) { return list_t{integer(keep(l, [](integer e) { return e > 0; }).size())}; }, {}, 15,
         "lam(fold(lam(lam(pw(when(lt(#0, 1), #1), #1 + 1))), 0, #0)), ?1 = 0", {{"[3, ?1, 1]", "[2]"}}},
    };

    std::printf("budgets: best-first %zu rewrites; mcts %zu simulations x depth %zu\n", k_rewrites, k_simulations,
                k_probing_depth);
    std::printf("cost  *: no larger than target   !: UNSOUND (misses a sample)\n\n");
    std::printf("%-28s %6s %6s | %-15s | %-15s\n", "problem", "lists", "target", "best-1st", "mcts");
    size_t solved_counts[2] = {0, 0};
    std::vector<bench_result> gated;
    std::vector<std::string> notes;
    const std::vector<solved> runs = solve_in_parallel(problems, solve, options);
    for (size_t index = 0; index < problems.size(); ++index) {
        const list_problem& p = problems[index];
        const bool skip_mcts = runs[index].skip_mcts;
        const outcome& best_first = runs[index].best_first;
        const outcome& mcts = runs[index].mcts;
        solved_counts[0] += best_first.cost <= p.target ? 1 : 0;
        solved_counts[1] += !skip_mcts && mcts.cost <= p.target ? 1 : 0;
        std::printf("%-28s %6zu %6zu | %s | %s\n", p.name.c_str(), runs[index].points, p.target,
                    cell(best_first, p.target).c_str(), skip_mcts ? "      (skipped)" : cell(mcts, p.target).c_str());
        std::fflush(stdout);
        gated.push_back(bench_result{.problem = p.name, .solver = "best-1st", .cost = best_first.cost,
                                     .target = p.target, .seconds = best_first.seconds, .sound = best_first.sound});
        if (!skip_mcts)
            gated.push_back(bench_result{.problem = p.name, .solver = "mcts", .cost = mcts.cost, .target = p.target,
                                         .seconds = mcts.seconds, .sound = mcts.sound});
        notes.push_back(p.name + "\n    input:    "
                        + (options.full_inputs ? best_first.input : abbreviate_piecewise(best_first.input)) + "\n    target:   " + p.target_text + "\n    best-1st: " + (options.full_inputs ? best_first.best : best_first.best.substr(0, 400))
                        + "\n    mcts:     " + mcts.best.substr(0, 160));
    }
    // reduce requests #51 to #54, and similar: list programs reduced by the laws of maps, filters and reverses
    const std::vector<program_problem> programs{
        {"#51 map fusion", "lam(map(lam(#0 + 1), map(lam(2 * #0), #0)))", {}, 9, "lam(map(lam(2 * #0 + 1), #0))"},
        {"map fusion, square of a shift", "lam(map(lam(#0^2), map(lam(#0 + 1), #0)))", {}, 9,
         "lam(map(lam((#0 + 1)^2), #0))"},
        {"map fusion, three maps", "lam(map(lam(#0 + 1), map(lam(#0 - 1), map(lam(3 * #0), #0))))", {}, 7,
         "lam(map(lam(3 * #0), #0))"},
        {"map fusion, the element used twice", "lam(map(lam(#0 * #0 + #0), map(lam(#0 + 1), #0)))", {}, 11,
         "lam(map(lam((#0 + 1) * (#0 + 2)), #0))"},
        {"map of the identity", "lam(map(lam(#0), filter(lam(lt(0, #0)), #0)))", {}, 7,
         "lam(filter(lam(lt(0, #0)), #0))"},
        {"#52 reverse twice", "lam(reverse(reverse(#0)))", {}, 2, "lam(#0)"},
        {"reverse around a map and a filter", "lam(reverse(map(lam(#0^2), filter(lam(lt(0, #0)), reverse(#0)))))", {},
         12, "lam(map(lam(#0^2), filter(lam(lt(0, #0)), #0)))"},
        {"#53 a hole making a map the identity", "lam(map(lam(#0 + ?0), map(lam(#0 - 1), #0)))", {{0, "1"}}, 2,
         "lam(#0), ?0 = 1"},
        {"a hole in one map's body", "lam(map(lam(?0 * #0 + 2 * #0), #0))", {{0, "-1"}}, 2, "lam(#0), ?0 = -1"},
        {"#54 filter twice", "lam(filter(lam(lt(0, #0)), filter(lam(lt(0, #0)), #0)))", {}, 7,
         "lam(filter(lam(lt(0, #0)), #0))"},
        {"filters on two conditions", "lam(filter(lam(lt(0, #0)), filter(lam(eq(mod(#0, 2), 0)), #0)))", {}, 13,
         "lam(filter(lam(and(eq(mod(#0, 2), 0), lt(0, #0))), #0))"},
        // reduce requests #72 to #74: folds that rebuild a list, holes where a list goes, a fold over a map
        {"#72 reverse written as a fold", "lam(fold(lam(lam(append(#1, cons(#0, nil)))), nil, #0))", {}, 3,
         "lam(reverse(#0))"},
        {"reverse as a fold, a hole for nil", "lam(fold(lam(lam(append(#1, cons(#0, ?0)))), nil, #0))", {{0, "nil"}},
         3, "lam(reverse(#0)), ?0 = nil"},
        {"#73 fold of cons, a hole as its base", "lam(fold(lam(lam(cons(#0, #1))), ?0, #0))", {{0, "nil"}}, 2,
         "lam(#0), ?0 = nil"},
        {"fold of cons is the identity", "lam(fold(lam(lam(cons(#0, #1))), nil, #0))", {}, 2, "lam(#0)"},
        {"appending nil", "lam(append(#0, nil))", {}, 2, "lam(#0)"},
        {"fold of cons onto a list", "lam(fold(lam(lam(cons(#0, #1))), cons(1, nil), #0))", {}, 7,
         "lam(append(#0, cons(1, nil)))"},
        {"#74 a fold over a map", "lam(fold(lam(lam(#0 + #1)), 0, map(lam(2 * #0), #0)))", {}, 11,
         "lam(fold(lam(lam(2 * #0 + #1)), 0, #0))"},
        {"the length of a map", "lam(fold(lam(lam(#1 + 1)), 0, map(lam(#0^2), #0)))", {}, 9,
         "lam(fold(lam(lam(#1 + 1)), 0, #0))"},
        {"a fold over a map of a map", "lam(fold(lam(lam(#0 + #1)), 0, map(lam(#0 + 1), map(lam(3 * #0), #0))))", {},
         13, "lam(fold(lam(lam(3 * #0 + 1 + #1)), 0, #0))"},
        // reduce request #75: a fragment recurring around different arguments named once as a helper
        {"#75 a helper used on two arguments",
         "lam(cons(fold(lam(lam(#0 + #1)), 0, map(lam(#0^2), #0)), cons(fold(lam(lam(#0 + #1)), 0, map(lam(#0^2), reverse(#0))), nil)))",
         {}, 25, "lam(let(lam(fold(lam(lam(#0 + #1)), 0, map(lam(#0^2), #0))), cons(app(#0, #1), cons(app(#0, reverse(#1)), nil))))"},
        {"a helper used three times",
         "lam(cons(fold(lam(lam(#0 + #1)), 1, map(lam(#0 * 3), #0)), cons(fold(lam(lam(#0 + #1)), 1, map(lam(#0 * 3), reverse(#0))), cons(fold(lam(lam(#0 + #1)), 1, map(lam(#0 * 3), map(lam(#0 + 1), #0))), nil))))",
         {}, 40, "lam(let(lam(fold(..., map(lam(#0 * 3), #0))), cons(app(#0, #1), cons(app(#0, reverse(#1)), ...))))"},
        {"a fragment used once stays", "lam(fold(lam(lam(#0 + #1)), 0, map(lam(#0^2), #0)))", {}, 13,
         "lam(fold(lam(lam(#0 + #1)), 0, map(lam(#0^2), #0)))"},
        {"a fold over a reverse stays", "lam(fold(lam(lam(#0 - #1)), 0, reverse(#0)))", {}, 10,
         "lam(fold(lam(lam(#0 - #1)), 0, reverse(#0)))"},
    };
    for (const program_problem& p : programs) {
        const outcome reached = run_program(p);
        solved_counts[0] += reached.cost <= p.target ? 1 : 0;
        std::printf("%-28s %6s %6zu | %s | %15s\n", p.name.c_str(), "-", p.target, cell(reached, p.target).c_str(),
                    "(skipped)");
        gated.push_back(bench_result{.problem = p.name, .solver = "best-1st", .cost = reached.cost,
                                     .target = p.target, .seconds = reached.seconds, .sound = reached.sound});
        notes.push_back(p.name + "\n    input:    " + reached.input + "\n    target:   " + p.target_text
                        + "\n    best-1st: " + reached.best);
    }
    std::printf("\nsolved (of %zu): best-1st %zu, mcts %zu\n\n", problems.size() + programs.size(), solved_counts[0],
                solved_counts[1]);
    for (const std::string& note : notes)
        std::printf("%s\n", note.c_str());
    return finish_bench(options, gated);
}
