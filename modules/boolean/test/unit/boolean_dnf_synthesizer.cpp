#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "synthesizers/boolean_dnf_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;

struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&));
};

struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>));
};

struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using test_dnf_synthesizer_t =
    boolean_dnf_synthesizer<NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// Every term written is appended to `written`, in order; the definition made is `made`.
struct BooleanDnfSynthesizerTest : public ::testing::Test {
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_definition = make_primitive("and", 2);
    definition_t or_definition = make_primitive("or", 2);
    definition_t not_definition = make_primitive("not", 1);
    definition_t true_definition = make_primitive("true", 0);
    definition_t false_definition = make_primitive("false", 0);

    test_dnf_synthesizer_t sut{write_terms,    make_definition, make_name,       and_definition,
                               or_definition,  not_definition,  true_definition, false_definition};

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_primitive("made", 0);
    std::vector<term> written;

    void SetUp() override {
        ON_CALL(make_name, make_name()).WillByDefault(Return("f1"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written.insert(written.end(), terms.begin(), terms.end());
                return expression_written;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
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

    static definition_t make_primitive(const char* name, size_t parameter_count) {
        function_definition::callable_t callable;
        const std::string spelled = name;
        if (spelled == "and") callable = &and_rows;
        if (spelled == "or") callable = &or_rows;
        if (spelled == "not") callable = &not_rows;
        if (spelled == "true") callable = &true_rows;
        if (spelled == "false" || spelled == "made") callable = &false_rows;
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

    static bool is_param(const term& checked, size_t index) {
        const term::param* param = std::get_if<term::param>(&checked.content);
        return param != nullptr && param->index == index;
    }

    static const term::call* as_call(const term& checked) {
        return std::get_if<term::call>(&checked.content);
    }

    // Both covers were written, and each gives every row's output.
    void expect_both_fit(const std::vector<example>& rows) {
        ASSERT_EQ(written.size(), 2u);
        for (const term& cover : written)
            EXPECT_EQ(evaluate(cover, inputs_of(rows)), outputs_of(rows));
    }
};

}

TEST_F(BooleanDnfSynthesizerTest, ReturnsTheDefinitionsMadeFromNewNamesAndTheWrittenExpressions) {
    const definition_t made_second = make_primitive("made", 0);
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(2);
    EXPECT_CALL(make_definition, make_definition(std::string("f1"), expression_written))
        .WillOnce(Return(made))
        .WillOnce(Return(made_second));
    const std::vector<definition_t> synthesized =
        sut.synthesize(function_signature{.parameter_count = 2},
                       {example{.inputs = {true, false}, .output = true},
                        example{.inputs = {false, false}, .output = false}});
    EXPECT_EQ(synthesized, (std::vector<definition_t>{made, made_second}));
    EXPECT_EQ(written.size(), 2u);
}

TEST_F(BooleanDnfSynthesizerTest, GivesOnlyFalseWhenEveryRowIsFalse) {
    const std::vector<definition_t> synthesized =
        sut.synthesize(function_signature{.parameter_count = 2},
                       {example{.inputs = {true, false}, .output = false},
                        example{.inputs = {false, true}, .output = false}});
    EXPECT_EQ(synthesized.size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, false_definition);
    EXPECT_TRUE(call->children.empty());
}

TEST_F(BooleanDnfSynthesizerTest, GivesOnlyFalseWhenThereAreNoRows) {
    const std::vector<definition_t> synthesized = sut.synthesize(function_signature{.parameter_count = 1}, {});
    EXPECT_EQ(synthesized.size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, false_definition);
}

TEST_F(BooleanDnfSynthesizerTest, GivesOnlyTrueWhenEveryRowIsTrue) {
    const std::vector<definition_t> synthesized =
        sut.synthesize(function_signature{.parameter_count = 2},
                       {example{.inputs = {true, false}, .output = true},
                        example{.inputs = {false, true}, .output = true}});
    EXPECT_EQ(synthesized.size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, true_definition);
    EXPECT_TRUE(call->children.empty());
}

TEST_F(BooleanDnfSynthesizerTest, DropsALiteralWhenNoFalseRowMatchesWithoutIt) {
    // x0 alone separates the rows, so x1 is dropped from the cube of (1, 0) and (1, 1) is already covered.
    const std::vector<example> rows{example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    expect_both_fit(rows);
    EXPECT_TRUE(is_param(written[0], 0));
}

TEST_F(BooleanDnfSynthesizerTest, WidensOverUnseenInputs) {
    // Only (1, 1) and (0, 0) are seen: x0 is dropped first, and x1 alone still avoids the false row.
    const std::vector<example> rows{example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {false, false}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    expect_both_fit(rows);
    EXPECT_TRUE(is_param(written[0], 1));
}

TEST_F(BooleanDnfSynthesizerTest, KeepsALiteralWhoseDropWouldMatchAFalseRow) {
    const std::vector<example> rows{example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {true, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    expect_both_fit(rows);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, and_definition);
    ASSERT_EQ(call->children.size(), 2u);
    EXPECT_TRUE(is_param(call->children[0], 0));
    EXPECT_TRUE(is_param(call->children[1], 1));
}

TEST_F(BooleanDnfSynthesizerTest, ProposesTheNegatedCoverOfTheFalseRowsSecond) {
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {true, true}, .output = true}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    expect_both_fit(rows);
    const term::call* negation = as_call(written[1]);
    ASSERT_NE(negation, nullptr);
    EXPECT_EQ(negation->definition, not_definition);
    ASSERT_EQ(negation->children.size(), 1u);
    const term::call* cube = as_call(negation->children[0]);
    ASSERT_NE(cube, nullptr);
    EXPECT_EQ(cube->definition, and_definition);
}

TEST_F(BooleanDnfSynthesizerTest, ProposesTheCoverOfTheTrueRowsFirst) {
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {true, true}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    expect_both_fit(rows);
    const term::call* first = as_call(written[0]);
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->definition, or_definition);
    const term::call* second = as_call(written[1]);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->definition, not_definition);
}

TEST_F(BooleanDnfSynthesizerTest, TheTwoCoversDifferOnAnUnseenInput) {
    // The true cover widens to x0; the negated false cover is `not(or(not x1, not x0))`, x0 and x1. On the unseen
    // (1, 0) the first gives true and the second false.
    const std::vector<example> rows{example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    expect_both_fit(rows);
    const columns unseen{.row_count = 1, .bits = {bit_column::pack({true}), bit_column::pack({false})}};
    EXPECT_EQ(evaluate(written[0], unseen), bit_column::pack({true}));
    EXPECT_EQ(evaluate(written[1], unseen), bit_column::pack({false}));
}

TEST_F(BooleanDnfSynthesizerTest, NegatesALiteralThatMustBeFalse) {
    const std::vector<example> rows{example{.inputs = {false}, .output = true},
                                    example{.inputs = {true}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 1}, rows);
    expect_both_fit(rows);
    const term::call* negation = as_call(written[0]);
    ASSERT_NE(negation, nullptr);
    EXPECT_EQ(negation->definition, not_definition);
    ASSERT_EQ(negation->children.size(), 1u);
    EXPECT_TRUE(is_param(negation->children[0], 0));
}

TEST_F(BooleanDnfSynthesizerTest, BothCoversFitEveryRowOfThreeInputMajority) {
    std::vector<example> rows;
    for (size_t bits = 0; bits < 8; ++bits) {
        const std::vector<bool> inputs{(bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0};
        const size_t ones = (inputs[0] ? 1 : 0) + (inputs[1] ? 1 : 0) + (inputs[2] ? 1 : 0);
        rows.push_back(example{.inputs = inputs, .output = ones >= 2});
    }
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_both_fit(rows);
}

TEST_F(BooleanDnfSynthesizerTest, BothCoversFitEveryRowOfThreeInputParity) {
    std::vector<example> rows;
    for (size_t bits = 0; bits < 8; ++bits) {
        const std::vector<bool> inputs{(bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0};
        rows.push_back(example{.inputs = inputs, .output = (inputs[0] != inputs[1]) != inputs[2]});
    }
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_both_fit(rows);
}

TEST_F(BooleanDnfSynthesizerTest, BothCoversFitSomeRowsOfFourInputs) {
    const std::vector<example> rows{example{.inputs = {true, false, true, true}, .output = true},
                                    example{.inputs = {false, false, true, false}, .output = false},
                                    example{.inputs = {true, true, false, false}, .output = true},
                                    example{.inputs = {false, true, true, true}, .output = false},
                                    example{.inputs = {true, true, true, false}, .output = false}};
    sut.synthesize(function_signature{.parameter_count = 4}, rows);
    expect_both_fit(rows);
}
