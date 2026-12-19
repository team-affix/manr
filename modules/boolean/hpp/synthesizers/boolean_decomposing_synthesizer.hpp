#ifndef BOOLEAN_DECOMPOSING_SYNTHESIZER_HPP
#define BOOLEAN_DECOMPOSING_SYNTHESIZER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "debug_assert.hpp"

// How many pairs of inputs a decomposition tries at each level; every pair when there are no more.
inline constexpr size_t k_boolean_default_max_splits = 8;
// How many decompositions deep a candidate may nest.
inline constexpr size_t k_boolean_default_max_decompositions = 8;

// Proposes a term that fits every row by functional decomposition: f(x) = h(g(x_S), x_R), where g reads a pair S of
// the inputs and gives one bit, and h reads that bit and the other inputs R. A pair is found from the rows alone: the
// rows are grouped by their inputs outside the pair, and two values of the pair conflict if some group gives them
// different outputs. Values that never conflict are grouped; a pair whose values fall into two groups, a split g
// telling the two apart, makes h one input narrower. g is not a single input (that would narrow nothing), and among
// the pairs tried the one most rows bear out is taken. g's table is made whole and plain: a value never seen joins
// the value both inputs false, whose group g tells by giving false. So there are five gates (and, either and-not, xor,
// or); each is synthesized by the part synthesizer the first time it is wanted, the smallest it proposes, and kept,
// shared by every candidate that calls it. h's rows are decomposed again, until no pair splits or the depth runs out,
// then synthesized whole by the part synthesizer, the smallest it proposes. The candidate is h's term with g's bit
// read by a call of g. Proposes nothing when no pair splits the rows.
template<typename ISynthesizePart, typename IReadTerms, typename IWriteTerms, typename IMakeDefinition,
         typename IMakeName, typename IDraw, typename IGetGate, typename ISetGate>
struct boolean_decomposing_synthesizer {
    boolean_decomposing_synthesizer(ISynthesizePart& synthesize_part, IReadTerms& read_terms,
                                    IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                    IMakeName& make_name, IDraw& draw, IGetGate& get_gate, ISetGate& set_gate,
                                    size_t max_splits = k_boolean_default_max_splits,
                                    size_t max_decompositions = k_boolean_default_max_decompositions);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    // The rows, packed: input `i` of row `r` is bit `i % 64` of word `r * word_count + i / 64`.
    struct packed_rows {
        size_t word_count;
        std::vector<uint64_t> words;
    };
    // A pair of inputs, the group each of its four values falls in, the value both inputs false in group 0, and how
    // many pairs of values the rows compared.
    struct split {
        size_t first;
        size_t second;
        std::vector<size_t> group_of;
        size_t support;
    };
    // Orders rows by their inputs outside a pair, read from a buffer of masked rows.
    struct masked_comparer {
        const std::vector<uint64_t>* masked;
        size_t word_count;
        bool operator()(uint32_t first, uint32_t second) const;
    };
    static constexpr size_t k_unseen = SIZE_MAX;

    std::optional<term> decompose(const std::vector<example>& rows, size_t input_count, size_t depth);
    std::optional<split> find_split(const std::vector<example>& rows, const packed_rows& packed, size_t input_count);
    static std::optional<split> group_values(const std::vector<example>& rows, const packed_rows& packed,
                                             size_t first, size_t second);
    std::optional<term> synthesize_whole(const std::vector<example>& rows, size_t input_count);
    std::shared_ptr<const function_definition> find_gate(const std::vector<size_t>& group_of);
    std::shared_ptr<const function_definition> find_smallest(const function_signature& signature,
                                                             const std::vector<example>& rows);
    static packed_rows pack_rows(const std::vector<example>& rows, size_t input_count);
    static term substitute_params(const term& written, const std::vector<term>& replacements);

    ISynthesizePart& synthesize_part_;
    IReadTerms& read_terms_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    IDraw& draw_;
    IGetGate& get_gate_;
    ISetGate& set_gate_;
    size_t max_splits_;
    size_t max_decompositions_;
};

#define BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE                                                                      \
    template<typename ISynthesizePart, typename IReadTerms, typename IWriteTerms, typename IMakeDefinition,          \
             typename IMakeName, typename IDraw, typename IGetGate, typename ISetGate>
#define BOOLEAN_DECOMPOSING_SYNTHESIZER                                                                               \
    boolean_decomposing_synthesizer<ISynthesizePart, IReadTerms, IWriteTerms, IMakeDefinition, IMakeName, IDraw,     \
                                    IGetGate, ISetGate>

BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
BOOLEAN_DECOMPOSING_SYNTHESIZER::boolean_decomposing_synthesizer(ISynthesizePart& synthesize_part,
                                                                 IReadTerms& read_terms, IWriteTerms& write_terms,
                                                                 IMakeDefinition& make_definition,
                                                                 IMakeName& make_name, IDraw& draw,
                                                                 IGetGate& get_gate, ISetGate& set_gate,
                                                                 size_t max_splits, size_t max_decompositions)
    : synthesize_part_(synthesize_part)
    , read_terms_(read_terms)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , draw_(draw)
    , get_gate_(get_gate)
    , set_gate_(set_gate)
    , max_splits_(max_splits)
    , max_decompositions_(max_decompositions) {}

BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_DECOMPOSING_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    const std::optional<term> decomposed = decompose(rows, signature.parameter_count, max_decompositions_);
    if (!decomposed.has_value()) return {};
    const std::vector<term> written{decomposed.value()};
    return {make_definition_.make_definition(make_name_.make_name(),
                                             write_terms_.write_terms(signature.parameter_count, written))};
}

// h's term over the rows' inputs with g's bit read by a call of g, or nothing when no pair splits the rows.
// Recursive.
BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::optional<term> BOOLEAN_DECOMPOSING_SYNTHESIZER::decompose(const std::vector<example>& rows, size_t input_count,
                                                               size_t depth) {
    if (depth == 0 || input_count < 3 || rows.empty()) return std::nullopt;
    const packed_rows packed = pack_rows(rows, input_count);
    const std::optional<split> found = find_split(rows, packed, input_count);
    if (!found.has_value()) return std::nullopt;
    const split& chosen = found.value();
    const std::shared_ptr<const function_definition> g = find_gate(chosen.group_of);
    if (g == nullptr) return std::nullopt;
    // h reads g's bit first, then the other inputs in order.
    std::vector<size_t> others;
    for (size_t input = 0; input < input_count; ++input)
        if (input != chosen.first && input != chosen.second) others.push_back(input);
    std::vector<example> h_rows;
    std::set<std::vector<bool>> seen;
    for (const example& row : rows) {
        const size_t value = (row.inputs[chosen.first] ? 1 : 0) + (row.inputs[chosen.second] ? 2 : 0);
        std::vector<bool> inputs{chosen.group_of[value] == 1};
        for (const size_t input : others) inputs.push_back(row.inputs[input]);
        if (!seen.insert(inputs).second) continue;
        h_rows.push_back(example{.inputs = std::move(inputs), .output = row.output});
    }
    const size_t h_input_count = input_count - 1;
    std::optional<term> h = decompose(h_rows, h_input_count, depth - 1);
    if (!h.has_value()) h = synthesize_whole(h_rows, h_input_count);
    if (!h.has_value()) return std::nullopt;
    std::vector<term> replacements;
    std::vector<term> pair;
    pair.push_back(term{.content = term::param{.index = chosen.first}});
    pair.push_back(term{.content = term::param{.index = chosen.second}});
    replacements.push_back(term{.content = term::call{.definition = g, .children = std::move(pair)}});
    for (const size_t input : others) replacements.push_back(term{.content = term::param{.index = input}});
    return substitute_params(h.value(), replacements);
}

// The pair, among those tried, whose values fall into two groups, g not a single input, that the most compared pairs
// of values bear out; nothing when none does.
BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::optional<typename BOOLEAN_DECOMPOSING_SYNTHESIZER::split> BOOLEAN_DECOMPOSING_SYNTHESIZER::find_split(
    const std::vector<example>& rows, const packed_rows& packed, size_t input_count) {
    const size_t pair_count = input_count * (input_count - 1) / 2;
    const bool every_pair = pair_count <= max_splits_;
    const size_t tries = every_pair ? pair_count : max_splits_;
    std::optional<split> best;
    size_t first = 0;
    size_t second = 1;
    for (size_t tried = 0; tried < tries; ++tried) {
        if (!every_pair) {
            first = draw_.draw(input_count);
            second = draw_.draw(input_count - 1);
            if (second >= first) ++second;
        }
        const std::optional<split> grouped =
            group_values(rows, packed, std::min(first, second), std::max(first, second));
        const bool better = grouped.has_value() && (!best.has_value() || grouped->support > best->support);
        if (better) best = grouped;
        if (!every_pair) continue;
        ++second;
        if (second < input_count) continue;
        ++first;
        second = first + 1;
    }
    return best;
}

// Groups the values of a pair of inputs by the rows: rows alike outside the pair compare their values, two values
// that give different outputs conflict, and a value joins the first group none of whose values it conflicts with.
// Nothing unless there are exactly two groups and the seen values are not told apart by one input of the pair alone.
BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::optional<typename BOOLEAN_DECOMPOSING_SYNTHESIZER::split> BOOLEAN_DECOMPOSING_SYNTHESIZER::group_values(
    const std::vector<example>& rows, const packed_rows& packed, size_t first, size_t second) {
    const size_t word_count = packed.word_count;
    std::vector<uint64_t> masked = packed.words;
    std::vector<uint32_t> order(rows.size());
    std::vector<uint8_t> values(rows.size());
    for (size_t row = 0; row < rows.size(); ++row) {
        uint64_t* const words = masked.data() + row * word_count;
        values[row] = static_cast<uint8_t>(((words[first / 64] >> (first % 64)) & 1) |
                                           (((words[second / 64] >> (second % 64)) & 1) << 1));
        words[first / 64] &= ~(uint64_t{1} << (first % 64));
        words[second / 64] &= ~(uint64_t{1} << (second % 64));
        order[row] = static_cast<uint32_t>(row);
    }
    std::sort(order.begin(), order.end(), masked_comparer{.masked = &masked, .word_count = word_count});
    bool conflict[4][4] = {};
    bool seen[4] = {};
    size_t support = 0;
    for (size_t start = 0; start < order.size();) {
        size_t end = start + 1;
        const masked_comparer compare{.masked = &masked, .word_count = word_count};
        while (end < order.size() && !compare(order[start], order[end])) ++end;
        for (size_t one = start; one < end; ++one) {
            seen[values[order[one]]] = true;
            for (size_t other = one + 1; other < end; ++other) {
                const uint8_t one_value = values[order[one]];
                const uint8_t other_value = values[order[other]];
                if (one_value == other_value) continue;
                ++support;
                if (rows[order[one]].output == rows[order[other]].output) continue;
                conflict[one_value][other_value] = true;
                conflict[other_value][one_value] = true;
            }
        }
        start = end;
    }
    std::vector<size_t> group_of(4, k_unseen);
    std::vector<std::vector<size_t>> groups;
    for (size_t value = 0; value < 4; ++value) {
        if (!seen[value]) continue;
        size_t joined = 0;
        for (; joined < groups.size(); ++joined) {
            bool fits = true;
            for (const size_t member : groups[joined]) fits = fits && !conflict[value][member];
            if (fits) break;
        }
        if (joined == groups.size()) groups.emplace_back();
        groups[joined].push_back(value);
        group_of[value] = joined;
    }
    if (groups.size() != 2) return std::nullopt;
    // One input alone telling the groups apart: every seen value's group is that input's bit, or its negation.
    for (size_t bit = 0; bit < 2; ++bit) {
        bool same = true;
        bool flipped = true;
        for (size_t value = 0; value < 4; ++value) {
            if (group_of[value] == k_unseen) continue;
            const size_t read = (value >> bit) & 1;
            same = same && group_of[value] == read;
            flipped = flipped && group_of[value] != read;
        }
        if (same || flipped) return std::nullopt;
    }
    // Made whole and plain: a value never seen joins the value both inputs false, whose group is 0.
    const size_t base = group_of[0] == k_unseen ? 0 : group_of[0];
    for (size_t value = 0; value < 4; ++value) {
        if (group_of[value] == k_unseen) group_of[value] = base;
        group_of[value] = group_of[value] == base ? 0 : 1;
    }
    return split{.first = first, .second = second, .group_of = std::move(group_of), .support = support};
}

BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::optional<term> BOOLEAN_DECOMPOSING_SYNTHESIZER::synthesize_whole(const std::vector<example>& rows,
                                                                      size_t input_count) {
    const std::shared_ptr<const function_definition> whole =
        find_smallest(function_signature{.parameter_count = input_count}, rows);
    if (whole == nullptr) return std::nullopt;
    return read_terms_.read_terms(*whole->expression).front();
}

// The gate of a whole table, synthesized from it the first time it is asked for and kept.
BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> BOOLEAN_DECOMPOSING_SYNTHESIZER::find_gate(
    const std::vector<size_t>& group_of) {
    size_t table = 0;
    for (size_t value = 0; value < 4; ++value) table |= group_of[value] << value;
    const std::shared_ptr<const function_definition>& kept = get_gate_.get_gate(table);
    if (kept != nullptr) return kept;
    std::vector<example> g_rows;
    for (size_t value = 0; value < 4; ++value)
        g_rows.push_back(example{.inputs = {(value & 1) == 1, (value & 2) == 2}, .output = group_of[value] == 1});
    const std::shared_ptr<const function_definition> made =
        find_smallest(function_signature{.parameter_count = 2}, g_rows);
    if (made != nullptr) set_gate_.set_gate(table, made);
    return made;
}

// The proposal of the part synthesizer with the fewest nodes, the first on a tie; null when it proposes nothing.
BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> BOOLEAN_DECOMPOSING_SYNTHESIZER::find_smallest(
    const function_signature& signature, const std::vector<example>& rows) {
    std::shared_ptr<const function_definition> smallest;
    for (const std::shared_ptr<const function_definition>& proposed : synthesize_part_.synthesize(signature, rows)) {
        const bool smaller =
            smallest == nullptr || proposed->expression->nodes.size() < smallest->expression->nodes.size();
        if (smaller) smallest = proposed;
    }
    return smallest;
}

BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
typename BOOLEAN_DECOMPOSING_SYNTHESIZER::packed_rows BOOLEAN_DECOMPOSING_SYNTHESIZER::pack_rows(
    const std::vector<example>& rows, size_t input_count) {
    DEBUG_ASSERT(rows.size() <= UINT32_MAX);
    const size_t word_count = (input_count + 63) / 64;
    packed_rows packed{.word_count = word_count, .words = std::vector<uint64_t>(rows.size() * word_count, 0)};
    for (size_t row = 0; row < rows.size(); ++row) {
        DEBUG_ASSERT(rows[row].inputs.size() == input_count);
        for (size_t input = 0; input < input_count; ++input)
            if (rows[row].inputs[input]) packed.words[row * word_count + input / 64] |= uint64_t{1} << (input % 64);
    }
    return packed;
}

// The term with each param replaced by a copy of its replacement. Recursive.
BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
term BOOLEAN_DECOMPOSING_SYNTHESIZER::substitute_params(const term& written, const std::vector<term>& replacements) {
    if (const term::param* const param = std::get_if<term::param>(&written.content))
        return replacements.at(param->index);
    const term::call& call = std::get<term::call>(written.content);
    std::vector<term> children;
    for (const term& child : call.children) children.push_back(substitute_params(child, replacements));
    return term{.content = term::call{.definition = call.definition, .children = std::move(children)}};
}

BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
bool BOOLEAN_DECOMPOSING_SYNTHESIZER::masked_comparer::operator()(uint32_t first, uint32_t second) const {
    const uint64_t* const one = masked->data() + first * word_count;
    const uint64_t* const other = masked->data() + second * word_count;
    for (size_t word = 0; word < word_count; ++word)
        if (one[word] != other[word]) return one[word] < other[word];
    return false;
}

#undef BOOLEAN_DECOMPOSING_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_DECOMPOSING_SYNTHESIZER

#endif
