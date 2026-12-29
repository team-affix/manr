#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/boolean_gate_store.hpp"
#include "infrastructure/boolean_and_callable.hpp"
#include "infrastructure/boolean_constant_callable.hpp"
#include "infrastructure/boolean_not_callable.hpp"
#include "infrastructure/boolean_or_callable.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/plain_evaluator.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/random_source.hpp"
#include "infrastructure/subtree_reader.hpp"
#include "infrastructure/term_reader.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "synthesizers/boolean_bdd_synthesizer.hpp"
#include "synthesizers/boolean_decomposing_synthesizer.hpp"

namespace {

using id_maker_t = id_maker<id_store, id_store>;
using definition_t = std::shared_ptr<const function_definition>;
using definition_maker_t = definition_maker<tracing_evaluator>;
using term_writer_t = term_writer<id_maker_t>;
using term_reader_t = term_reader<subtree_reader>;
using bdd_synthesizer_t = boolean_bdd_synthesizer<term_writer_t, definition_maker_t, name_maker>;
using decomposing_synthesizer_t = boolean_decomposing_synthesizer<bdd_synthesizer_t, term_reader_t, term_writer_t,
                                                                  definition_maker_t, name_maker, random_source,
                                                                  boolean_gate_store, boolean_gate_store>;

// The decomposing synthesizer over the real decision-diagram synthesizer for its parts, with the real primitives,
// writer and reader; every proposal is checked by evaluating it plainly on every row.
struct BooleanDecomposingSynthesizerIntegrationTest : public ::testing::Test {
    id_store next_id;
    id_maker_t ids{next_id, next_id};
    tracing_evaluator evaluator;
    definition_maker_t definitions{evaluator};
    term_writer_t writer{ids};
    subtree_reader subtrees;
    term_reader_t reader{subtrees};
    primitive_maker primitives;
    name_maker names;
    random_source draws{7};
    bit_reader bits;
    plain_evaluator<bit_reader> row_evaluator{bits};
    definition_t conjunction = primitives.make_primitive("and", 2, boolean_and_callable());
    definition_t disjunction = primitives.make_primitive("or", 2, boolean_or_callable());
    definition_t negation = primitives.make_primitive("not", 1, boolean_not_callable());
    definition_t truth = primitives.make_primitive("true", 0, boolean_constant_callable(true));
    definition_t falsity = primitives.make_primitive("false", 0, boolean_constant_callable(false));
    bdd_synthesizer_t bdd{writer, definitions, names, conjunction, disjunction, negation, truth, falsity};
    boolean_gate_store gates;
    decomposing_synthesizer_t sut{bdd, reader, writer, definitions, names, draws, gates, gates};

    // Every row of `input_count` inputs whose output is the parity of its inputs.
    static std::vector<example> make_parity_rows(size_t input_count) {
        std::vector<example> rows;
        for (uint64_t number = 0; number < (uint64_t{1} << input_count); ++number) {
            std::vector<bool> inputs;
            bool odd = false;
            for (size_t input = 0; input < input_count; ++input) {
                inputs.push_back(((number >> input) & 1) == 1);
                odd = odd != inputs.back();
            }
            rows.push_back(example{.inputs = inputs, .output = odd});
        }
        return rows;
    }

    // Distinct random rows, each output a coin flip.
    static std::vector<example> make_random_rows(size_t input_count, size_t row_count, std::mt19937_64& random) {
        std::vector<example> rows;
        std::set<std::vector<bool>> seen;
        for (size_t row = 0; row < row_count; ++row) {
            std::vector<bool> inputs;
            for (size_t input = 0; input < input_count; ++input) inputs.push_back((random() & 1) == 1);
            if (!seen.insert(inputs).second) continue;
            rows.push_back(example{.inputs = inputs, .output = (random() & 1) == 1});
        }
        return rows;
    }

    bool fit_rows(const function_definition& proposed, const std::vector<example>& rows) const {
        for (const example& row : rows) {
            const std::vector<bool> given = row_evaluator.evaluate(*proposed.expression, row.inputs);
            if (given.size() != 1 || given.front() != row.output) return false;
        }
        return true;
    }

    // The nodes of a definition's body and of the body of every helper it reaches, each helper once.
    static size_t count_nodes(const function_definition& counted, std::set<const expression*>& visited) {
        if (counted.expression == nullptr || !visited.insert(counted.expression.get()).second) return 0;
        size_t total = counted.expression->nodes.size();
        for (const auto& [id, inner] : counted.expression->nodes) {
            const node::call* const call = std::get_if<node::call>(&inner.content);
            if (call != nullptr) total += count_nodes(*call->definition, visited);
        }
        return total;
    }

    static size_t count_all_nodes(const function_definition& counted) {
        std::set<const expression*> visited;
        return count_nodes(counted, visited);
    }
};

}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, ProposesOneTermThatFitsEveryRowOfParity) {
    const std::vector<example> rows = make_parity_rows(6);
    const std::vector<definition_t> proposed = sut.synthesize(function_signature{.parameter_count = 6}, rows);
    ASSERT_EQ(proposed.size(), 1u);
    EXPECT_TRUE(fit_rows(*proposed.front(), rows));
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, MakesParitySmallerThanTheSmallestDecisionTree) {
    const std::vector<example> rows = make_parity_rows(8);
    const std::vector<definition_t> proposed = sut.synthesize(function_signature{.parameter_count = 8}, rows);
    ASSERT_EQ(proposed.size(), 1u);
    size_t smallest_tree = SIZE_MAX;
    for (const definition_t& tree : bdd.synthesize(function_signature{.parameter_count = 8}, rows))
        smallest_tree = std::min(smallest_tree, count_all_nodes(*tree));
    EXPECT_LT(count_all_nodes(*proposed.front()) * 4, smallest_tree);
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, EveryProposalFitsEveryRowOnManyRandomPartialFunctions) {
    std::mt19937_64 random(11);
    size_t proposing = 0;
    for (size_t trial = 0; trial < 300; ++trial) {
        const size_t input_count = 3 + random() % 9;
        const size_t row_count = 1 + random() % (size_t{1} << std::min<size_t>(input_count, 9));
        const std::vector<example> rows = make_random_rows(input_count, row_count, random);
        const std::vector<definition_t> proposed =
            sut.synthesize(function_signature{.parameter_count = input_count}, rows);
        ASSERT_LE(proposed.size(), 1u);
        if (proposed.empty()) continue;
        ++proposing;
        EXPECT_TRUE(fit_rows(*proposed.front(), rows)) << "trial " << trial;
    }
    EXPECT_GT(proposing, 30u);
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, EveryProposalFitsWhenThereAreMorePairsThanItTries) {
    std::mt19937_64 random(13);
    decomposing_synthesizer_t narrow{bdd, reader, writer, definitions, names, draws, gates, gates, 4, 3};
    for (size_t trial = 0; trial < 100; ++trial) {
        const size_t input_count = 8 + random() % 20;
        const std::vector<example> rows = make_random_rows(input_count, 50 + random() % 400, random);
        const std::vector<definition_t> proposed =
            narrow.synthesize(function_signature{.parameter_count = input_count}, rows);
        if (proposed.empty()) continue;
        EXPECT_TRUE(fit_rows(*proposed.front(), rows)) << "trial " << trial;
    }
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, ProposesNothingWhenTheOutputIsOneInput) {
    std::vector<example> rows = make_parity_rows(5);
    for (example& row : rows) row.output = row.inputs[3];
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 5}, rows).empty());
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, ProposesNothingOnFewerThanThreeInputsOrNoRows) {
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, make_parity_rows(2)).empty());
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 4}, {}).empty());
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, DecomposesTheConjunctionOfTwoXorsThroughBothPairs) {
    // (x0 xor x1) and (x2 xor x3), with x4 ignored: the pairs (0, 1) and (2, 3) each fall into two groups.
    std::vector<example> rows = make_parity_rows(5);
    for (example& row : rows) row.output = (row.inputs[0] != row.inputs[1]) && (row.inputs[2] != row.inputs[3]);
    const std::vector<definition_t> proposed = sut.synthesize(function_signature{.parameter_count = 5}, rows);
    ASSERT_EQ(proposed.size(), 1u);
    EXPECT_TRUE(fit_rows(*proposed.front(), rows));
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, TheSameDrawsProposeTheSameTerm) {
    std::mt19937_64 random(5);
    const std::vector<example> rows = make_random_rows(20, 300, random);
    random_source first_draws(3);
    random_source second_draws(3);
    name_maker first_names;
    name_maker second_names;
    boolean_gate_store first_gates;
    boolean_gate_store second_gates;
    decomposing_synthesizer_t first{bdd, reader, writer, definitions, first_names, first_draws, first_gates,
                                    first_gates, 4, 4};
    decomposing_synthesizer_t second{bdd, reader, writer, definitions, second_names, second_draws, second_gates,
                                     second_gates, 4, 4};
    const std::vector<definition_t> one = first.synthesize(function_signature{.parameter_count = 20}, rows);
    const std::vector<definition_t> other = second.synthesize(function_signature{.parameter_count = 20}, rows);
    ASSERT_EQ(one.size(), other.size());
    if (one.empty()) return;
    EXPECT_EQ(count_all_nodes(*one.front()), count_all_nodes(*other.front()));
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, CallsOneSharedGateForEveryXorInParity) {
    const std::vector<example> rows = make_parity_rows(7);
    const std::vector<definition_t> one = sut.synthesize(function_signature{.parameter_count = 7}, rows);
    const std::vector<definition_t> other = sut.synthesize(function_signature{.parameter_count = 7}, rows);
    ASSERT_EQ(one.size(), 1u);
    ASSERT_EQ(other.size(), 1u);
    std::set<const function_definition*> called;
    for (const definition_t& proposed : {one.front(), other.front()})
        for (const auto& [id, inner] : proposed->expression->nodes)
            if (const node::call* const call = std::get_if<node::call>(&inner.content))
                called.insert(call->definition.get());
    // The xor gate (its table 0110) and whatever h's last two inputs need; every call of it is one definition.
    ASSERT_NE(gates.get_gate(0b0110), nullptr);
    EXPECT_TRUE(called.contains(gates.get_gate(0b0110).get()));
    for (size_t table = 0; table < 16; ++table) {
        if (table == 0b0110 || gates.get_gate(table) == nullptr) continue;
        EXPECT_FALSE(called.contains(gates.get_gate(table).get())) << "table " << table;
    }
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, KeepsOnlyPlainGatesThatAreNeitherConstantNorOneInput) {
    std::mt19937_64 random(17);
    for (size_t trial = 0; trial < 200; ++trial) {
        const size_t input_count = 3 + random() % 8;
        const std::vector<example> rows = make_random_rows(input_count, 1 + random() % 200, random);
        sut.synthesize(function_signature{.parameter_count = input_count}, rows);
    }
    size_t kept = 0;
    for (size_t table = 0; table < 16; ++table) {
        if (gates.get_gate(table) == nullptr) continue;
        ++kept;
        const bool plain = (table & 1) == 0;
        const bool one_input = table == 0b1010 || table == 0b1100;
        EXPECT_TRUE(plain && table != 0 && !one_input) << "table " << table;
        for (size_t value = 0; value < 4; ++value) {
            const std::vector<bool> given =
                row_evaluator.evaluate(*gates.get_gate(table)->expression, {(value & 1) == 1, (value & 2) == 2});
            ASSERT_EQ(given.size(), 1u);
            EXPECT_EQ(given.front(), ((table >> value) & 1) == 1) << "table " << table << " value " << value;
        }
    }
    EXPECT_GE(kept, 3u);
}

TEST_F(BooleanDecomposingSynthesizerIntegrationTest, LeavesAPairWhoseSeenValuesAreOneInputAlone) {
    // Only the values (x0, x1) = (1, 0) and (0, 1) are seen, and the output is x1 xor x2 xor x3: x1 alone, or x0
    // negated, tells the pair's two groups apart, so the pair (0, 1) must not be split by a gate.
    std::vector<example> rows;
    for (size_t number = 0; number < 16; ++number) {
        const bool x1 = (number & 1) == 1;
        const bool x2 = (number & 2) == 2;
        const bool x3 = (number & 4) == 4;
        if ((number & 8) == 8) continue;
        rows.push_back(example{.inputs = {!x1, x1, x2, x3}, .output = x1 != (x2 != x3)});
    }
    sut.synthesize(function_signature{.parameter_count = 4}, rows);
    EXPECT_EQ(gates.get_gate(0b0100), nullptr);
    EXPECT_EQ(gates.get_gate(0b0010), nullptr);
}
