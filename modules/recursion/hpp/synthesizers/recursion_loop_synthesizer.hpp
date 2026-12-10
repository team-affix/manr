#ifndef RECURSION_LOOP_SYNTHESIZER_HPP
#define RECURSION_LOOP_SYNTHESIZER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The most steps a loop's state is followed for while its test is learned, and the steps a loop may take when it is
// checked, unless the caller says otherwise.
inline constexpr size_t k_recursion_default_max_orbit = 16;
inline constexpr size_t k_recursion_default_steps_per_loop = 10000;

// Proposes a while loop for a function of two arguments of one type: out(until(done, step, pair(x0, x1))), which
// steps the pair until the test holds and returns one of its parts. Euclid's gcd is first(until(second = 0,
// (a, b) → (b, a mod b), pair(x0, x1))). Each part of the step is a small term over the pair's parts, enumerated on
// the rows; the test is a cut of its own. A step is followed from each row's pair (its orbit, up to the most steps,
// until it fails, stands still or grows far past the data's values), and the loop must stop at a state whose part is
// the row's output, the last such or else the first: the states before it are the test's rows giving false, and it
// the row giving true. The test is the first candidate the collector fits on them, and the loop is kept only when
// running it on every row gives the row's output. Steps are tried smallest first, and the first loop kept is
// proposed.
template<typename IEnumerateTerms, typename ICollectCandidates, typename ICompareValues, typename IPrintValue,
         typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
struct recursion_loop_synthesizer {
    recursion_loop_synthesizer(IEnumerateTerms& enumerate_terms, ICollectCandidates& collect_candidates,
                     ICompareValues& compare_values, IPrintValue& print_value, IInlineCall& inline_call,
                     IWriteTerm& write_term, IMakeDefinition& make_definition, const type* part_type,
                     const type* pair_type, const type* boolean_type,
                     std::shared_ptr<const function_definition> make_pair,
                     std::shared_ptr<const function_definition> first,
                     std::shared_ptr<const function_definition> second,
                     std::shared_ptr<const function_definition> until, size_t max_orbit = k_recursion_default_max_orbit,
                     size_t steps_per_loop = k_recursion_default_steps_per_loop);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;
    using state_t = std::vector<std::any>;

    std::vector<state_t> follow_orbit(const function_definition& first_part, const function_definition& second_part,
                                      state_t state, size_t longest_print) const;
    std::optional<std::vector<example>> read_tests(const std::vector<std::vector<state_t>>& orbits,
                                                   const std::vector<example>& rows, size_t out,
                                                   bool last) const;
    bool run_rows(const function_definition& test, const function_definition& first_part,
                  const function_definition& second_part, size_t out, const std::vector<example>& rows) const;
    definition_t write_loop(const function_signature& signature, const definition_t& test,
                            const definition_t& first_part, const definition_t& second_part, size_t out) const;
    static std::any call(const function_definition& called, const state_t& state, size_t& remaining_steps);

    IEnumerateTerms& enumerate_terms_;
    ICollectCandidates& collect_candidates_;
    ICompareValues& compare_values_;
    IPrintValue& print_value_;
    IInlineCall& inline_call_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* part_type_;
    const type* pair_type_;
    const type* boolean_type_;
    definition_t make_pair_;
    definition_t first_;
    definition_t second_;
    definition_t until_;
    size_t max_orbit_;
    size_t steps_per_loop_;
};

#define RECURSION_LOOP_SYNTHESIZER_TEMPLATE                                                                            \
    template<typename IEnumerateTerms, typename ICollectCandidates, typename ICompareValues, typename IPrintValue,     \
             typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
#define RECURSION_LOOP_SYNTHESIZER                                                                                     \
    recursion_loop_synthesizer<IEnumerateTerms, ICollectCandidates, ICompareValues, IPrintValue, IInlineCall,          \
                               IWriteTerm,                                                                             \
                     IMakeDefinition>

RECURSION_LOOP_SYNTHESIZER_TEMPLATE
RECURSION_LOOP_SYNTHESIZER::recursion_loop_synthesizer(IEnumerateTerms& enumerate_terms,
                                                       ICollectCandidates& collect_candidates,
                                   ICompareValues& compare_values, IPrintValue& print_value,
                                   IInlineCall& inline_call, IWriteTerm& write_term,
                                   IMakeDefinition& make_definition, const type* part_type, const type* pair_type,
                                   const type* boolean_type, definition_t make_pair, definition_t first,
                                   definition_t second, definition_t until, size_t max_orbit,
                                   size_t steps_per_loop)
    : enumerate_terms_(enumerate_terms)
    , collect_candidates_(collect_candidates)
    , compare_values_(compare_values)
    , print_value_(print_value)
    , inline_call_(inline_call)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , part_type_(part_type)
    , pair_type_(pair_type)
    , boolean_type_(boolean_type)
    , make_pair_(std::move(make_pair))
    , first_(std::move(first))
    , second_(std::move(second))
    , until_(std::move(until))
    , max_orbit_(max_orbit)
    , steps_per_loop_(steps_per_loop) {}

RECURSION_LOOP_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_LOOP_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                        const std::vector<example>& rows) const {
    const std::vector<const type*> parts{part_type_, part_type_};
    if (signature.parameter_types != parts || signature.return_type != part_type_ || rows.empty()) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    size_t longest_print = 0;
    for (const example& row : rows) {
        inputs.push_back(row.inputs);
        for (const std::any& value : {row.inputs[0], row.inputs[1], row.output})
            longest_print = std::max(longest_print, print_value_.print_value(part_type_, value).size());
    }
    std::vector<definition_t> steps;
    std::vector<std::optional<size_t>> projected;
    const std::shared_ptr<const std::vector<default_banked_term>> part_bank =
        enumerate_terms_.enumerate_terms(parts, inputs);
    for (const default_banked_term& part : *part_bank) {
        if (part.value_type != part_type_) continue;
        steps.push_back(make_definition_.make_definition("part", write_term_.write_term(parts, part.built)));
        const term::param* param = std::get_if<term::param>(&part.built.content);
        projected.push_back(param == nullptr ? std::nullopt : std::optional<size_t>(param->index));
    }
    const function_signature test_signature{.parameter_types = parts, .return_type = boolean_type_};
    for (size_t first_index = 0; first_index < steps.size(); ++first_index)
        for (size_t second_index = 0; second_index < steps.size(); ++second_index) {
            const bool stands_still = projected[first_index] == std::optional<size_t>(0) &&
                                      projected[second_index] == std::optional<size_t>(1);
            if (stands_still) continue;
            const function_definition& first_part = *steps[first_index];
            const function_definition& second_part = *steps[second_index];
            std::vector<std::vector<state_t>> orbits;
            std::vector<bool> reaching{true, true};
            for (const example& row : rows) {
                orbits.push_back(follow_orbit(first_part, second_part, row.inputs, longest_print));
                for (size_t out = 0; out < 2; ++out) {
                    bool reached = false;
                    for (const state_t& state : orbits.back())
                        reached = reached || compare_values_.compare_values(part_type_, state[out], row.output);
                    reaching[out] = reaching[out] && reached;
                }
                if (!reaching[0] && !reaching[1]) break;
            }
            for (size_t out = 0; out < 2; ++out)
                for (const bool last : {true, false}) {
                    if (!reaching[out]) continue;
                    const std::optional<std::vector<example>> tests = read_tests(orbits, rows, out, last);
                    if (!tests.has_value()) continue;
                    const std::vector<definition_t> fitted =
                        collect_candidates_.collect_candidates(test_signature, tests.value());
                    if (fitted.empty() || !run_rows(*fitted.front(), first_part, second_part, out, rows)) continue;
                    return write_loop(signature, fitted.front(), steps[first_index], steps[second_index], out);
                }
        }
    return nullptr;
}

// The states the step takes a state through, from it: until a step fails, stands still or makes a part whose print
// is over twice the longest of the data's, and at most the most steps.
RECURSION_LOOP_SYNTHESIZER_TEMPLATE
std::vector<std::vector<std::any>> RECURSION_LOOP_SYNTHESIZER::follow_orbit(const function_definition& first_part,
                                                                  const function_definition& second_part,
                                                                  state_t state, size_t longest_print) const {
    std::vector<state_t> orbit{state};
    while (orbit.size() <= max_orbit_) {
        size_t remaining_steps = steps_per_loop_;
        state_t next;
        try {
            next = {call(first_part, state, remaining_steps), call(second_part, state, remaining_steps)};
        } catch (const evaluation_failure&) {
            break;
        }
        const bool still = compare_values_.compare_values(part_type_, next[0], state[0]) &&
                           compare_values_.compare_values(part_type_, next[1], state[1]);
        if (still) break;
        const bool grown = print_value_.print_value(part_type_, next[0]).size() > 2 * longest_print ||
                           print_value_.print_value(part_type_, next[1]).size() > 2 * longest_print;
        if (grown) break;
        orbit.push_back(next);
        state = std::move(next);
    }
    return orbit;
}

// The test's rows: in each row's orbit, the states before the one it stops at give false and that one true, stopping
// at the last state whose part is the row's output, or else the first; nothing when a row has none, one state is
// read both ways, or the loop never steps.
RECURSION_LOOP_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> RECURSION_LOOP_SYNTHESIZER::read_tests(
    const std::vector<std::vector<state_t>>& orbits,
                                                                 const std::vector<example>& rows, size_t out,
                                                                 bool last) const {
    std::map<std::string, example> tests;
    bool steps = false;
    for (size_t row = 0; row < rows.size(); ++row) {
        const std::vector<state_t>& orbit = orbits[row];
        std::optional<size_t> stop;
        for (size_t time = 0; time < orbit.size(); ++time) {
            if (!compare_values_.compare_values(part_type_, orbit[time][out], rows[row].output)) continue;
            if (stop.has_value() && !last) break;
            stop = time;
        }
        if (!stop.has_value()) return std::nullopt;
        steps = steps || stop.value() > 0;
        for (size_t time = 0; time <= stop.value(); ++time) {
            const bool done = time == stop.value();
            const std::string key = print_value_.print_value(part_type_, orbit[time][0]) + "\x1f" +
                                    print_value_.print_value(part_type_, orbit[time][1]);
            const auto [found, inserted] =
                tests.emplace(key, example{.inputs = orbit[time], .output = std::any(done)});
            if (!inserted && std::any_cast<bool>(found->second.output) != done) return std::nullopt;
        }
    }
    if (!steps) return std::nullopt;
    std::vector<example> test_rows;
    for (const auto& [key, test_row] : tests)
        test_rows.push_back(test_row);
    return test_rows;
}

// Whether stepping each row's pair until the test holds, within the steps a loop may take, leaves the row's output
// as the part.
RECURSION_LOOP_SYNTHESIZER_TEMPLATE
bool RECURSION_LOOP_SYNTHESIZER::run_rows(const function_definition& test, const function_definition& first_part,
                                const function_definition& second_part, size_t out,
                                const std::vector<example>& rows) const {
    for (const example& row : rows) {
        state_t state = row.inputs;
        size_t remaining_steps = steps_per_loop_;
        try {
            while (!std::any_cast<bool>(call(test, state, remaining_steps)))
                state = {call(first_part, state, remaining_steps), call(second_part, state, remaining_steps)};
        } catch (const evaluation_failure&) {
            return false;
        }
        if (!compare_values_.compare_values(part_type_, state[out], row.output)) return false;
    }
    return true;
}

// out(until(test, step, pair(x0, x1))), the test and the step each a definition over a pair with the fitted test and
// parts inlined on its first and second.
RECURSION_LOOP_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_LOOP_SYNTHESIZER::write_loop(const function_signature& signature,
                                                                        const definition_t& test,
                                                                        const definition_t& first_part,
                                                                        const definition_t& second_part,
                                                                        size_t out) const {
    const term paired{.content = term::param{.index = 0}};
    const std::vector<term> parts{term{.content = term::call{.definition = first_, .children = {paired}}},
                                  term{.content = term::call{.definition = second_, .children = {paired}}}};
    const definition_t done =
        make_definition_.make_definition("done", write_term_.write_term({pair_type_}, inline_call_.inline_call(test,
                                                                                                         parts)));
    const term stepped{.content = term::call{.definition = make_pair_,
                                             .children = {inline_call_.inline_call(first_part, parts),
                                                          inline_call_.inline_call(second_part, parts)}}};
    const definition_t step = make_definition_.make_definition("step", write_term_.write_term({pair_type_}, stepped));
    const term started{.content = term::call{.definition = make_pair_,
                                             .children = {term{.content = term::param{.index = 0}},
                                                          term{.content = term::param{.index = 1}}}}};
    const term looped{.content = term::call{
                          .definition = out == 0 ? first_ : second_,
                          .children = {term{.content = term::call{
                              .definition = until_,
                              .children = {term{.content = term::reference{.definition = done}},
                                           term{.content = term::reference{.definition = step}}, started}}}}}};
    return make_definition_.make_definition("looped", write_term_.write_term(signature.parameter_types, looped));
}

// The value of a definition over the two parts of a state.
RECURSION_LOOP_SYNTHESIZER_TEMPLATE
std::any RECURSION_LOOP_SYNTHESIZER::call(const function_definition& called, const state_t& state,
                                          size_t& remaining_steps) {
    record scratch{.output = {}, .steps = 0, .evaluations = {}};
    return called.callable(scratch, remaining_steps, state.data());
}

#undef RECURSION_LOOP_SYNTHESIZER_TEMPLATE
#undef RECURSION_LOOP_SYNTHESIZER

#endif
