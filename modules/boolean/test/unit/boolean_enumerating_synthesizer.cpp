#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "synthesizers/boolean_enumerating_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using definition_t = std::shared_ptr<const function_definition>;

struct MockGetDefinitions {
    MOCK_METHOD(const std::vector<definition_t>&, get_definitions, ());
};

struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&));
};

struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>));
};

struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using test_enumerating_synthesizer_t =
    boolean_enumerating_synthesizer<NiceMock<MockGetDefinitions>, NiceMock<MockWriteTerms>,
                                    NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// The vocabulary handed out is `vocabulary`; every term written is appended to `written`, in order; `not` counts its
// calls and keeps how many rows each was on.
struct BooleanEnumeratingSynthesizerTest : public ::testing::Test {
    NiceMock<MockGetDefinitions> get_definitions;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    size_t not_calls = 0;
    std::vector<size_t> not_row_counts;
    definition_t and_definition = make_primitive("and", 2, &and_rows);
    definition_t or_definition = make_primitive("or", 2, &or_rows);
    definition_t not_definition =
        make_primitive("not", 1, [this](record& owner, size_t& remaining_steps, const columns& arguments) {
            ++not_calls;
            not_row_counts.push_back(arguments.row_count);
            return not_rows(owner, remaining_steps, arguments);
        });
    definition_t true_definition = make_primitive("true", 0, &true_rows);
    definition_t false_definition = make_primitive("false", 0, &false_rows);
    std::vector<definition_t> vocabulary{and_definition, or_definition, not_definition, true_definition,
                                         false_definition};

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_primitive("made", 0, &false_rows);
    std::vector<term> written;

    std::vector<example> nand_rows{example{.inputs = {false, false}, .output = true},
                                   example{.inputs = {false, true}, .output = true},
                                   example{.inputs = {true, false}, .output = true},
                                   example{.inputs = {true, true}, .output = false}};

    void SetUp() override {
        ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(vocabulary));
        ON_CALL(make_name, make_name()).WillByDefault(Return("f1"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written.insert(written.end(), terms.begin(), terms.end());
                return expression_written;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }

    test_enumerating_synthesizer_t make_sut(size_t max_candidates, size_t max_size, size_t max_fits) {
        return test_enumerating_synthesizer_t(get_definitions, write_terms, make_definition, make_name,
                                              max_candidates, max_size, max_fits);
    }

    void expect_every_written_fits(const std::vector<example>& rows) {
        for (const term& found : written)
            EXPECT_EQ(evaluate(found, inputs_of(rows)), outputs_of(rows));
    }

    // The bit one row of a column holds.
    static bool bit_at(const bit_column& column, size_t row) {
        return bit_reader{}.read_bit(column, row);
    }

    static bit_column and_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) && bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column or_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) || bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column not_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = !bit_at(arguments.bits[0], row);
        return bit_column::pack(given);
    }

    static bit_column true_rows(record&, size_t&, const columns& arguments) {
        return bit_column::fill(arguments.row_count, true);
    }

    static bit_column false_rows(record&, size_t&, const columns& arguments) {
        return bit_column::fill(arguments.row_count, false);
    }

    static definition_t make_primitive(const char* name, size_t parameter_count,
                                       function_definition::callable_t callable) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = callable, .expression = nullptr});
    }

    // The bits a tree gives on every row of some inputs, all the rows at once.
    static bit_column evaluate(const term& evaluated, const columns& inputs) {
        if (const term::param* param = std::get_if<term::param>(&evaluated.content)) return inputs.bits[param->index];
        const term::call& call = std::get<term::call>(evaluated.content);
        columns arguments{.row_count = inputs.row_count, .bits = {}};
        for (const term& child : call.children)
            arguments.bits.push_back(evaluate(child, inputs));
        record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = 1000;
        return call.definition->callable(scratch, remaining_steps, arguments);
    }

    // The rows' inputs, by column.
    static columns inputs_of(const std::vector<example>& rows) {
        const size_t input_count = rows.empty() ? 0 : rows.front().inputs.size();
        std::vector<std::vector<bool>> bits(input_count, std::vector<bool>(rows.size()));
        for (size_t row = 0; row < rows.size(); ++row)
            for (size_t input = 0; input < input_count; ++input)
                bits[input][row] = rows[row].inputs[input];
        columns made{.row_count = rows.size(), .bits = {}};
        for (const std::vector<bool>& column : bits)
            made.bits.push_back(bit_column::pack(column));
        return made;
    }

    // The rows' outputs, one per row.
    static bit_column outputs_of(const std::vector<example>& rows) {
        std::vector<bool> outputs;
        for (const example& row : rows)
            outputs.push_back(row.output);
        return bit_column::pack(outputs);
    }

    static size_t count_nodes(const term& counted) {
        const term::call* call = std::get_if<term::call>(&counted.content);
        if (call == nullptr) return 1;
        size_t nodes = 1;
        for (const term& child : call->children)
            nodes += count_nodes(child);
        return nodes;
    }
};

}

TEST_F(BooleanEnumeratingSynthesizerTest, ReturnsTheDefinitionMadeFromTheNewNameAndTheWrittenExpression) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, 1);
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f1"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows), (std::vector<definition_t>{made}));
    EXPECT_EQ(written.size(), 1u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAnInputFirstWhenTheRowsCopyIt) {
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    const std::vector<example> rows{example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, false}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    ASSERT_FALSE(written.empty());
    const term::param* param = std::get_if<term::param>(&written[0].content);
    ASSERT_NE(param, nullptr);
    EXPECT_EQ(param->index, 1u);
    expect_every_written_fits(rows);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAnInputBeforeALargerTreeThatAlsoFits) {
    // `and(x0, true)` and `or(x0, false)` fit as well, but the size-1 param comes first.
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {true, false}, .output = true},
                    example{.inputs = {false, true}, .output = false}});
    ASSERT_GT(written.size(), 1u);
    EXPECT_EQ(count_nodes(written[0]), 1u);
    EXPECT_GT(count_nodes(written[1]), 1u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAConstantFirstWhenEveryRowGivesIt) {
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = true}});
    ASSERT_FALSE(written.empty());
    const term::call* call = std::get_if<term::call>(&written[0].content);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, true_definition);
    EXPECT_TRUE(call->children.empty());
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesTheSmallestFittingTreeFirst) {
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    sut.synthesize(function_signature{.parameter_count = 2}, nand_rows);
    ASSERT_FALSE(written.empty());
    EXPECT_EQ(count_nodes(written[0]), 4u);
    expect_every_written_fits(nand_rows);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesSeveralFitsInOrderOfSize) {
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    const std::vector<definition_t> synthesized = sut.synthesize(function_signature{.parameter_count = 2}, nand_rows);
    ASSERT_GT(written.size(), 1u);
    EXPECT_EQ(synthesized.size(), written.size());
    for (size_t index = 1; index < written.size(); ++index)
        EXPECT_LE(count_nodes(written[index - 1]), count_nodes(written[index]));
    EXPECT_GT(count_nodes(written.back()), count_nodes(written.front()));
    expect_every_written_fits(nand_rows);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesNoMoreFitsThanItMay) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, 2);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(2);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows).size(), 2u);
    EXPECT_EQ(written.size(), 2u);
    expect_every_written_fits(nand_rows);
}

TEST_F(BooleanEnumeratingSynthesizerTest, StopsTryingOnceItHasFoundAsManyFitsAsItMay) {
    // With only `not`, x0 fits at once: nothing else is tried, so `not` never runs.
    vocabulary = {not_definition};
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, 1);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1},
                             {example{.inputs = {false}, .output = false}, example{.inputs = {true}, .output = true}})
                  .size(),
              1u);
    EXPECT_EQ(not_calls, 0u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAFitWhoseOutputsRepeatAnEarlierTreeButDoesNotBuildOnIt) {
    // x0 fits, and `not(not(x0))` repeats it and fits too; it is not built on, so `not(not(not(x0)))` is never tried:
    // `not` runs once on each of two trees, on both rows at once.
    vocabulary = {not_definition};
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    const std::vector<example> rows{example{.inputs = {false}, .output = false},
                                    example{.inputs = {true}, .output = true}};
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1}, rows).size(), 2u);
    EXPECT_EQ(not_calls, 2u);
    EXPECT_EQ(not_row_counts, (std::vector<size_t>{2, 2}));
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(count_nodes(written[0]), 1u);
    EXPECT_EQ(count_nodes(written[1]), 3u);
    expect_every_written_fits(rows);
}

TEST_F(BooleanEnumeratingSynthesizerTest, DropsTreesWhoseOutputsRepeatAnEarlierTree) {
    // With only `not`, `not(x0)` is new and `not(not(x0))` repeats `x0`, so nothing larger is ever built: `not` runs
    // twice, each time on both rows at once, and nothing fits.
    vocabulary = {not_definition};
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    const std::vector<definition_t> synthesized = sut.synthesize(
        function_signature{.parameter_count = 1},
        {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = true}});
    EXPECT_TRUE(synthesized.empty());
    EXPECT_EQ(not_calls, 2u);
    EXPECT_EQ(not_row_counts, (std::vector<size_t>{2, 2}));
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesNothingOnceItHasTriedAsManyTreesAsItMay) {
    vocabulary = {and_definition, not_definition};
    test_enumerating_synthesizer_t sut = make_sut(4, k_boolean_default_max_size, k_boolean_default_max_fits);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows).empty());
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesNothingWhenTheFittingTreeIsLargerThanItMayBuild) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, 3, k_boolean_default_max_fits);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows).empty());
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesOnlyTreesOfAtMostTheLargestSize) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, 4, k_boolean_default_max_fits);
    const std::vector<definition_t> synthesized = sut.synthesize(function_signature{.parameter_count = 2}, nand_rows);
    ASSERT_FALSE(synthesized.empty());
    EXPECT_EQ(synthesized.front(), made);
    ASSERT_EQ(written.size(), synthesized.size());
    for (const term& found : written)
        EXPECT_EQ(count_nodes(found), 4u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, SkipsACallWhoseDefinitionFails) {
    const definition_t failing =
        make_primitive("failing", 1, [](record&, size_t&, const columns&) -> bit_column {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
        });
    vocabulary = {failing, not_definition};
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = false}});
    ASSERT_FALSE(written.empty());
    const term::call* call = std::get_if<term::call>(&written[0].content);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, not_definition);
    for (const term& found : written)
        EXPECT_NE(std::get<term::call>(found.content).definition, failing);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesNoTreeThatFitsSomeRowsButNotAll) {
    // On the first three rows x0 gives the outputs, but not on the fourth; with only `not` nothing else fits either.
    vocabulary = {not_definition};
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2},
                               {example{.inputs = {false, false}, .output = false},
                                example{.inputs = {true, false}, .output = true},
                                example{.inputs = {false, true}, .output = false},
                                example{.inputs = {true, true}, .output = false}})
                    .empty());
}

TEST_F(BooleanEnumeratingSynthesizerTest, CallsADefinitionOncePerTreeOnEveryRowAtOnce) {
    // With only `not` over one input, `not(x0)` and `not(not(x0))` are the two calls tried, each on all four rows.
    vocabulary = {not_definition};
    test_enumerating_synthesizer_t sut =
        make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size, k_boolean_default_max_fits);
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = true},
                    example{.inputs = {true}, .output = false}, example{.inputs = {false}, .output = false}});
    EXPECT_EQ(not_row_counts, (std::vector<size_t>{4, 4}));
}
