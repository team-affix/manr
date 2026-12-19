#ifndef BOOLEAN_BDD_SYNTHESIZER_HPP
#define BOOLEAN_BDD_SYNTHESIZER_HPP

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "debug_assert.hpp"

// Proposes decision trees over the input bits that fit every row, written in `and`, `or` and `not`: one for each
// input that splits the rows, tested at the top. Below the top, each side splits on the input that tells its outputs
// apart best (the least entropy left, the lowest input on a tie), and so on, so logic that belongs together stays
// under one branch rather than spread over a flat cover. Trying every top keeps a greedy first choice, which a
// multiplexer's data inputs win over its selector, from hiding the small tree. Rows of one output give that constant
// alone (false for none). An input on which every row agrees
// leaves the other side unseen and free, so it is not tested at all. A side that is a constant folds into the
// branch: `x` and `not x` alone, else `x or ...`, `not x and ...` and their mirrors, and otherwise
// `(x and ...) or (not x and ...)`. The rows are packed once, each row's inputs into machine words, and the inputs are
// counted for a set of rows eight at a time: each byte of a row's inputs is spread by a table into eight one-byte
// counters held in one word, so scoring every input costs one addition a row per eight inputs, not a bit read each.
template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
struct boolean_bdd_synthesizer {
    boolean_bdd_synthesizer(IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                            std::shared_ptr<const function_definition> and_definition,
                            std::shared_ptr<const function_definition> or_definition,
                            std::shared_ptr<const function_definition> not_definition,
                            std::shared_ptr<const function_definition> true_definition,
                            std::shared_ptr<const function_definition> false_definition);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    // The rows, packed: input `i` of row `r` is bit `i % 64` of word `r * word_count + i / 64`.
    struct packed_rows {
        size_t input_count;
        size_t word_count;
        std::vector<uint64_t> words;
        std::vector<bool> outputs;
    };
    // How many of some rows set each input, among them all and among those whose output is true.
    struct input_counts {
        std::vector<size_t> highs;
        std::vector<size_t> true_highs;
    };
    // Some of the packed rows, by index, in the order given.
    using rows_t = std::vector<uint32_t>;

    static packed_rows pack_rows(const std::vector<example>& rows, size_t input_count);
    // How many rows the one-byte counters may add before they are read and emptied.
    static constexpr size_t k_lane_capacity = 255;

    static std::vector<uint64_t> make_spreads();
    input_counts count_inputs(const packed_rows& packed, const rows_t& rows) const;
    static void read_lanes(std::vector<uint64_t>& lanes, size_t input_count, std::vector<size_t>& counted);
    static size_t count_trues(const packed_rows& packed, const rows_t& rows);
    term build_tree(const packed_rows& packed, const rows_t& rows, size_t input_count) const;
    term split_rows(const packed_rows& packed, const rows_t& rows, size_t input, size_t input_count) const;
    term join_branches(size_t input, term high, term low) const;
    term make_test(size_t input, bool negated) const;
    term make_call_of_one(const std::shared_ptr<const function_definition>& definition, term child) const;
    term make_call(const std::shared_ptr<const function_definition>& definition, term first, term second) const;
    bool match_constant(const term& built, bool value) const;

    // For each byte, a word whose byte `i` is bit `i` of it.
    std::vector<uint64_t> spreads_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    std::shared_ptr<const function_definition> and_definition_;
    std::shared_ptr<const function_definition> or_definition_;
    std::shared_ptr<const function_definition> not_definition_;
    std::shared_ptr<const function_definition> true_definition_;
    std::shared_ptr<const function_definition> false_definition_;
};

#define BOOLEAN_BDD_SYNTHESIZER_TEMPLATE template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
#define BOOLEAN_BDD_SYNTHESIZER boolean_bdd_synthesizer<IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
BOOLEAN_BDD_SYNTHESIZER::boolean_bdd_synthesizer(IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                                 IMakeName& make_name,
                                                 std::shared_ptr<const function_definition> and_definition,
                                                 std::shared_ptr<const function_definition> or_definition,
                                                 std::shared_ptr<const function_definition> not_definition,
                                                 std::shared_ptr<const function_definition> true_definition,
                                                 std::shared_ptr<const function_definition> false_definition)
    : spreads_(make_spreads())
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , and_definition_(std::move(and_definition))
    , or_definition_(std::move(or_definition))
    , not_definition_(std::move(not_definition))
    , true_definition_(std::move(true_definition))
    , false_definition_(std::move(false_definition)) {}

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_BDD_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    const packed_rows packed = pack_rows(rows, signature.parameter_count);
    rows_t all(rows.size());
    for (size_t row = 0; row < rows.size(); ++row)
        all[row] = static_cast<uint32_t>(row);
    // An input splits the rows if they disagree on their outputs and some take each value of the input.
    const input_counts counted = count_inputs(packed, all);
    const size_t trues = count_trues(packed, all);
    const bool disagree = trues > 0 && trues < rows.size();
    std::vector<term> trees;
    for (size_t input = 0; input < signature.parameter_count; ++input) {
        const bool splits = disagree && counted.highs[input] > 0 && counted.highs[input] < rows.size();
        if (!splits) continue;
        trees.push_back(split_rows(packed, all, input, signature.parameter_count));
    }
    // Rows no input splits agree, or cannot be told apart.
    if (trees.empty()) trees.push_back(build_tree(packed, all, 0));
    std::vector<std::shared_ptr<const function_definition>> proposed;
    for (term& tree : trees) {
        std::vector<term> written;
        written.push_back(std::move(tree));
        proposed.push_back(make_definition_.make_definition(
            make_name_.make_name(), write_terms_.write_terms(signature.parameter_count, written)));
    }
    return proposed;
}

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
typename BOOLEAN_BDD_SYNTHESIZER::packed_rows BOOLEAN_BDD_SYNTHESIZER::pack_rows(const std::vector<example>& rows,
                                                                                size_t input_count) {
    DEBUG_ASSERT(rows.size() <= UINT32_MAX);
    const size_t word_count = (input_count + 63) / 64;
    packed_rows packed{.input_count = input_count,
                       .word_count = word_count,
                       .words = std::vector<uint64_t>(rows.size() * word_count, 0),
                       .outputs = std::vector<bool>(rows.size())};
    for (size_t row = 0; row < rows.size(); ++row) {
        DEBUG_ASSERT(rows[row].inputs.size() == input_count);
        for (size_t input = 0; input < input_count; ++input)
            if (rows[row].inputs[input]) packed.words[row * word_count + input / 64] |= uint64_t{1} << (input % 64);
        packed.outputs[row] = rows[row].output;
    }
    return packed;
}

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
std::vector<uint64_t> BOOLEAN_BDD_SYNTHESIZER::make_spreads() {
    std::vector<uint64_t> spreads(256, 0);
    for (size_t byte = 0; byte < 256; ++byte)
        for (size_t bit = 0; bit < 8; ++bit)
            if (((byte >> bit) & 1) == 1) spreads[byte] |= uint64_t{1} << (8 * bit);
    return spreads;
}

// Counts each input over some rows, eight inputs to a word of one-byte counters: each row adds, for each byte of its
// inputs, that byte spread a bit to a counter, and adds it again to the counters of true rows if its output is true.
// The counters are read and emptied before any can pass 255.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
typename BOOLEAN_BDD_SYNTHESIZER::input_counts BOOLEAN_BDD_SYNTHESIZER::count_inputs(const packed_rows& packed,
                                                                                    const rows_t& rows) const {
    input_counts counted{.highs = std::vector<size_t>(packed.input_count, 0),
                         .true_highs = std::vector<size_t>(packed.input_count, 0)};
    const size_t byte_count = (packed.input_count + 7) / 8;
    std::vector<uint64_t> lanes(byte_count, 0);
    std::vector<uint64_t> true_lanes(byte_count, 0);
    size_t added = 0;
    for (const uint32_t row : rows) {
        const uint64_t* const words = packed.words.data() + row * packed.word_count;
        const uint64_t true_mask = packed.outputs[row] ? ~uint64_t{0} : uint64_t{0};
        for (size_t byte = 0; byte < byte_count; ++byte) {
            const uint64_t spread = spreads_[(words[byte / 8] >> (8 * (byte % 8))) & 0xFF];
            lanes[byte] += spread;
            true_lanes[byte] += spread & true_mask;
        }
        if (++added < k_lane_capacity) continue;
        read_lanes(lanes, packed.input_count, counted.highs);
        read_lanes(true_lanes, packed.input_count, counted.true_highs);
        added = 0;
    }
    read_lanes(lanes, packed.input_count, counted.highs);
    read_lanes(true_lanes, packed.input_count, counted.true_highs);
    return counted;
}

// Adds each input's one-byte counter into its count, and empties the counters.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
void BOOLEAN_BDD_SYNTHESIZER::read_lanes(std::vector<uint64_t>& lanes, size_t input_count,
                                         std::vector<size_t>& counted) {
    for (size_t byte = 0; byte < lanes.size(); ++byte) {
        for (size_t lane = 0; lane < 8 && byte * 8 + lane < input_count; ++lane)
            counted[byte * 8 + lane] += static_cast<size_t>((lanes[byte] >> (8 * lane)) & 0xFF);
        lanes[byte] = 0;
    }
}

BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
size_t BOOLEAN_BDD_SYNTHESIZER::count_trues(const packed_rows& packed, const rows_t& rows) {
    size_t trues = 0;
    for (const uint32_t row : rows)
        trues += packed.outputs[row] ? 1 : 0;
    return trues;
}

// The branch on an input between the trees for the rows on each side of it.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::split_rows(const packed_rows& packed, const rows_t& rows, size_t input,
                                         size_t input_count) const {
    rows_t high;
    rows_t low;
    const size_t word = input / 64;
    const uint64_t bit = uint64_t{1} << (input % 64);
    for (const uint32_t row : rows)
        ((packed.words[row * packed.word_count + word] & bit) != 0 ? high : low).push_back(row);
    // An input is split on only if rows take each of its values; were the counts wrong, the same rows would be split
    // again forever.
    DEBUG_ASSERT(!high.empty() && !low.empty());
    return join_branches(input, build_tree(packed, high, input_count), build_tree(packed, low, input_count));
}

// The tree for some rows: a constant if they agree, else a branch on the input that splits them best. Recursive.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::build_tree(const packed_rows& packed, const rows_t& rows, size_t input_count) const {
    const size_t ones = count_trues(packed, rows);
    const bool agree = ones == 0 || ones == rows.size();
    // Rows that disagree on equal inputs cannot be told apart: the likelier output stands for them all.
    const bool split_possible = !agree && input_count > 0;
    if (!split_possible) {
        const bool value = ones * 2 > rows.size();
        return term{.content = term::call{.definition = value ? true_definition_ : false_definition_,
                                          .children = {}}};
    }
    const input_counts counted = count_inputs(packed, rows);
    size_t best_input = input_count;
    double best_entropy = 0.0;
    for (size_t input = 0; input < input_count; ++input) {
        // Rows and ones on each side of the split: [side][0] rows, [side][1] ones.
        const size_t counts[2][2] = {{rows.size() - counted.highs[input], ones - counted.true_highs[input]},
                                     {counted.highs[input], counted.true_highs[input]}};
        const bool splits = counts[0][0] > 0 && counts[1][0] > 0;
        if (!splits) continue;
        double entropy = 0.0;
        for (const auto& side : counts) {
            const double share_one = static_cast<double>(side[1]) / static_cast<double>(side[0]);
            for (const double share : {share_one, 1.0 - share_one})
                if (share > 0.0) entropy -= static_cast<double>(side[0]) * share * std::log2(share);
        }
        const bool better = best_input == input_count || entropy < best_entropy;
        if (!better) continue;
        best_input = input;
        best_entropy = entropy;
    }
    // Every input agrees across the rows, so they cannot be split.
    if (best_input == input_count) return build_tree(packed, rows, 0);
    return split_rows(packed, rows, best_input, input_count);
}

// The branch on an input between the trees for its high and low sides, a constant side folded in.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::join_branches(size_t input, term high, term low) const {
    const bool high_true = match_constant(high, true);
    const bool high_false = match_constant(high, false);
    const bool low_true = match_constant(low, true);
    const bool low_false = match_constant(low, false);
    if (high_true && low_false) return make_test(input, false);
    if (high_false && low_true) return make_test(input, true);
    if (high_true) return make_call(or_definition_, make_test(input, false), std::move(low));
    if (high_false) return make_call(and_definition_, make_test(input, true), std::move(low));
    if (low_true) return make_call(or_definition_, make_test(input, true), std::move(high));
    if (low_false) return make_call(and_definition_, make_test(input, false), std::move(high));
    term high_branch = make_call(and_definition_, make_test(input, false), std::move(high));
    term low_branch = make_call(and_definition_, make_test(input, true), std::move(low));
    return make_call(or_definition_, std::move(high_branch), std::move(low_branch));
}

// The input, or its negation.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::make_test(size_t input, bool negated) const {
    term tested{.content = term::param{.index = input}};
    if (!negated) return tested;
    return make_call_of_one(not_definition_, std::move(tested));
}

// A call of a definition on one child, which is moved in, never copied.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::make_call_of_one(const std::shared_ptr<const function_definition>& definition,
                                               term child) const {
    std::vector<term> children;
    children.push_back(std::move(child));
    return term{.content = term::call{.definition = definition, .children = std::move(children)}};
}

// A call of a definition on two children, which are moved in, never copied: a braced list would copy each whole
// subtree, so every branch of a deep tree would copy all of the tree below it.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
term BOOLEAN_BDD_SYNTHESIZER::make_call(const std::shared_ptr<const function_definition>& definition, term first,
                                        term second) const {
    std::vector<term> children;
    children.reserve(2);
    children.push_back(std::move(first));
    children.push_back(std::move(second));
    return term{.content = term::call{.definition = definition, .children = std::move(children)}};
}

// Whether a tree is the constant `value`.
BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
bool BOOLEAN_BDD_SYNTHESIZER::match_constant(const term& built, bool value) const {
    const term::call* const call = std::get_if<term::call>(&built.content);
    return call != nullptr && call->definition == (value ? true_definition_ : false_definition_);
}

#undef BOOLEAN_BDD_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_BDD_SYNTHESIZER

#endif
