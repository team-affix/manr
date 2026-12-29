#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/example_transposer.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/plain_evaluator.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/vocabulary_store.hpp"
#include "infrastructure/rank_spreader.hpp"
#include "infrastructure/wiring_drawer.hpp"
#include "synthesizers/boolean_helper_synthesizer.hpp"
#include "synthesizers/boolean_tabled_helper_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using id_maker_t = id_maker<id_store, id_store>;
using definition_t = std::shared_ptr<const function_definition>;
using definition_maker_t = definition_maker<tracing_evaluator>;
using term_writer_t = term_writer<id_maker_t>;
using wiring_drawer_t = wiring_drawer<rank_spreader>;
using plain_evaluator_t = plain_evaluator<bit_reader>;
using helper_synthesizer_t = boolean_helper_synthesizer<example_transposer, vocabulary_store, term_writer_t,
                                                        definition_maker_t, name_maker, wiring_drawer_t>;
using tabled_helper_synthesizer_t =
    boolean_tabled_helper_synthesizer<vocabulary_store, term_writer_t, plain_evaluator_t, definition_maker_t,
                                      name_maker, wiring_drawer_t, bit_reader>;

// A proposal as compared: its name, the helper it calls and the input wired to each of its params.
struct call_t {
    std::string name;
    const function_definition* helper;
    std::vector<size_t> wiring;
    auto operator<=>(const call_t&) const = default;
};

// The tabled helper synthesizer against the one that calls each helper on all the rows at once for every wiring, with
// real helpers (random trees of `and`, `or` and `not`, evaluated by the tracing evaluator) on random rows: both must
// propose the same calls in the same order, whichever way the tabled one fits each helper, by its table or evaluating
// it plainly one row at a time.
struct BooleanTabledHelperSynthesizerIntegrationTest : public ::testing::Test {
    id_store next_id;
    id_maker_t ids{next_id, next_id};
    tracing_evaluator evaluator;
    definition_maker_t definitions{evaluator};
    term_writer_t writer{ids};
    primitive_maker primitives;
    example_transposer transposer;
    bit_reader reader;
    plain_evaluator_t row_evaluator{reader};
    vocabulary_store vocabulary;
    name_maker plain_names;
    name_maker tabled_names;
    std::mt19937_64 random{20261216};

    definition_t conjunction = primitives.make_primitive("and", 2, [](record&, size_t&, const columns& arguments) {
        const bit_reader reader;
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = reader.read_bit(arguments.bits[0], row) && reader.read_bit(arguments.bits[1], row);
        return bit_column::pack(given);
    });
    definition_t disjunction = primitives.make_primitive("or", 2, [](record&, size_t&, const columns& arguments) {
        const bit_reader reader;
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = reader.read_bit(arguments.bits[0], row) || reader.read_bit(arguments.bits[1], row);
        return bit_column::pack(given);
    });
    definition_t negation = primitives.make_primitive("not", 1, [](record&, size_t&, const columns& arguments) {
        const bit_reader reader;
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = !reader.read_bit(arguments.bits[0], row);
        return bit_column::pack(given);
    });
    // Gives its argument, but refuses to run on more than four rows at once.
    definition_t picky = primitives.make_primitive("picky", 1, [](record&, size_t&, const columns& arguments) {
        if (arguments.row_count > 4)
            throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
        return arguments.bits[0];
    });

    size_t draw(size_t bound) { return static_cast<size_t>(random() % bound); }

    term make_tree(size_t param_count, size_t depth) {
        const size_t kind = depth == 0 ? 0 : draw(4);
        if (kind == 0) return term{.content = term::param{.index = draw(param_count)}};
        if (kind == 1) return term{.content = term::call{.definition = negation,
                                                         .children = {make_tree(param_count, depth - 1)}}};
        const definition_t& joined = kind == 2 ? conjunction : disjunction;
        return term{.content = term::call{.definition = joined,
                                          .children = {make_tree(param_count, depth - 1),
                                                       make_tree(param_count, depth - 1)}}};
    }
    definition_t make_helper(size_t param_count, const std::string& name) {
        return definitions.make_definition(name, writer.write_terms(param_count, {make_tree(param_count, 3)}));
    }
    // Rows over `input_count` inputs; the output is a helper of the vocabulary, wired at random, on some draws, so
    // something fits, and random bits on the others.
    std::vector<example> make_rows(size_t input_count, size_t row_count, const std::vector<definition_t>& helpers) {
        std::vector<example> rows;
        for (size_t row = 0; row < row_count; ++row) {
            std::vector<bool> inputs;
            for (size_t input = 0; input < input_count; ++input)
                inputs.push_back(draw(2) == 1);
            rows.push_back(example{.inputs = inputs, .output = draw(2) == 1});
        }
        if (helpers.empty() || row_count == 0 || draw(3) == 0) return rows;
        const definition_t& target = helpers[draw(helpers.size())];
        std::vector<size_t> wiring;
        for (size_t param = 0; param < target->parameter_count; ++param)
            wiring.push_back(draw(input_count));
        columns arguments{.row_count = row_count, .bits = {}};
        for (const size_t input : wiring) {
            std::vector<bool> column;
            for (const example& row : rows)
                column.push_back(row.inputs[input]);
            arguments.bits.push_back(bit_column::pack(column));
        }
        record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = 1000000;
        const bit_column outputs = target->callable(scratch, remaining_steps, arguments);
        for (size_t row = 0; row < row_count; ++row)
            rows[row].output = reader.read_bit(outputs, row);
        return rows;
    }
    static std::vector<call_t> read_calls(const std::vector<definition_t>& proposed) {
        std::vector<call_t> calls;
        for (const definition_t& definition : proposed) {
            const expression& written = *definition->expression;
            EXPECT_EQ(written.roots.size(), 1u);
            const node::call& placed = std::get<node::call>(written.nodes.at(written.roots.front()).content);
            call_t read{.name = definition->name, .helper = placed.definition.get(), .wiring = {}};
            for (const node_id child : placed.children)
                read.wiring.push_back(std::get<node::param>(written.nodes.at(child).content).index);
            calls.push_back(read);
        }
        return calls;
    }
    // Both synthesizers on the same vocabulary and rows, each listing wirings with its own drawer, so both try
    // the same wirings; the tabled one tables helpers of at most `max_tabled_params` params. Returns the calls
    // proposed, after expecting them the same.
    std::vector<call_t> expect_same_calls(const function_signature& signature, const std::vector<example>& rows,
                                          size_t max_wirings, size_t max_tabled_params) {
        rank_spreader spreader;
        wiring_drawer_t plain_drawer{spreader};
        wiring_drawer_t tabled_drawer{spreader};
        helper_synthesizer_t plain{transposer, vocabulary, writer, definitions, plain_names, plain_drawer, max_wirings};
        tabled_helper_synthesizer_t tabled{vocabulary,    writer, row_evaluator, definitions,      tabled_names,
                                           tabled_drawer, reader, max_wirings,   max_tabled_params};
        const std::vector<call_t> plain_calls = read_calls(plain.synthesize(signature, rows));
        const std::vector<call_t> tabled_calls = read_calls(tabled.synthesize(signature, rows));
        EXPECT_EQ(plain_calls, tabled_calls);
        return plain_calls;
    }
};

}

TEST_F(BooleanTabledHelperSynthesizerIntegrationTest, ProposesWhatCallingOnEveryWiringProposesOnRandomHelpersAndRows) {
    size_t proposing = 0;
    for (size_t trial = 0; trial < 300; ++trial) {
        std::vector<definition_t> helpers;
        const size_t helper_count = 1 + draw(4);
        for (size_t index = 0; index < helper_count; ++index)
            helpers.push_back(make_helper(1 + draw(4), "h" + std::to_string(index)));
        std::vector<definition_t> words{conjunction, disjunction, negation};
        words.insert(words.end(), helpers.begin(), helpers.end());
        vocabulary.set_definitions(words);
        const size_t input_count = 1 + draw(6);
        const std::vector<example> rows = make_rows(input_count, 1 + draw(40), helpers);
        const std::vector<call_t> calls =
            expect_same_calls(function_signature{.parameter_count = input_count}, rows, 2000, 12);
        proposing += calls.empty() ? 0 : 1;
    }
    // Most trials must propose something, or the comparison proves little.
    EXPECT_GT(proposing, 150u);
}

TEST_F(BooleanTabledHelperSynthesizerIntegrationTest, ProposesTheSameWhenEveryHelperIsCalledOnTheRowsInstead) {
    size_t proposing = 0;
    for (size_t trial = 0; trial < 100; ++trial) {
        std::vector<definition_t> helpers{make_helper(1 + draw(3), "h0"), make_helper(1 + draw(3), "h1")};
        vocabulary.set_definitions(helpers);
        const size_t input_count = 1 + draw(5);
        const std::vector<example> rows = make_rows(input_count, 1 + draw(30), helpers);
        const std::vector<call_t> calls =
            expect_same_calls(function_signature{.parameter_count = input_count}, rows, 2000, 0);
        proposing += calls.empty() ? 0 : 1;
    }
    EXPECT_GT(proposing, 50u);
}

TEST_F(BooleanTabledHelperSynthesizerIntegrationTest, ProposesTheSameWhenSomeHelpersAreTabledAndOthersAreNot) {
    size_t proposing = 0;
    for (size_t trial = 0; trial < 100; ++trial) {
        std::vector<definition_t> helpers{make_helper(1, "h0"), make_helper(2, "h1"), make_helper(3, "h2"),
                                          make_helper(4, "h3")};
        vocabulary.set_definitions(helpers);
        const size_t input_count = 1 + draw(5);
        const std::vector<example> rows = make_rows(input_count, 1 + draw(30), helpers);
        const std::vector<call_t> calls =
            expect_same_calls(function_signature{.parameter_count = input_count}, rows, 2000, 2);
        proposing += calls.empty() ? 0 : 1;
    }
    EXPECT_GT(proposing, 50u);
}

TEST_F(BooleanTabledHelperSynthesizerIntegrationTest, StopsAfterAsManyWiringsAsTheOtherDoes) {
    for (size_t trial = 0; trial < 100; ++trial) {
        std::vector<definition_t> helpers{make_helper(1, "h0"), make_helper(2, "h1"), make_helper(2, "h2")};
        vocabulary.set_definitions(helpers);
        const size_t input_count = 1 + draw(5);
        const std::vector<example> rows = make_rows(input_count, 1 + draw(20), helpers);
        expect_same_calls(function_signature{.parameter_count = input_count}, rows, draw(30), draw(3));
    }
}

TEST_F(BooleanTabledHelperSynthesizerIntegrationTest, AHelperOfMoreParamsThanTabledIsStillFitted) {
    // h(x0 … x12) = x12: thirteen params, more than the twelve tabled, so it is called on the rows.
    const definition_t wide = definitions.make_definition(
        "wide", writer.write_terms(13, {term{.content = term::param{.index = 12}}}));
    vocabulary.set_definitions({wide});
    const std::vector<example> rows{example{.inputs = {true}, .output = true},
                                    example{.inputs = {false}, .output = false}};
    const std::vector<call_t> calls = expect_same_calls(function_signature{.parameter_count = 1}, rows, 2000, 12);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls.front().wiring, std::vector<size_t>(13, 0));
}

TEST_F(BooleanTabledHelperSynthesizerIntegrationTest, AHelperWhoseTableCannotBeMadeIsCalledOnTheRowsInstead) {
    // picky(x) refuses more than four rows: its table of two settings is made, but a helper of three params calling
    // it on its table's eight rows is refused, and is then called on the three rows, where it fits.
    const definition_t wrapped = definitions.make_definition(
        "wrapped", writer.write_terms(3, {term{.content = term::call{.definition = picky,
                                                                       .children = {term{.content = term::param{
                                                                           .index = 2}}}}}}));
    vocabulary.set_definitions({wrapped});
    const std::vector<example> rows{example{.inputs = {true, false}, .output = false},
                                    example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, true}, .output = true}};
    const std::vector<call_t> calls = expect_same_calls(function_signature{.parameter_count = 2}, rows, 2000, 12);
    // Param 2 must be wired to x1; params 0 and 1 to anything: four wirings.
    ASSERT_EQ(calls.size(), 4u);
    for (const call_t& call : calls)
        EXPECT_EQ(call.wiring[2], 1u);
}
