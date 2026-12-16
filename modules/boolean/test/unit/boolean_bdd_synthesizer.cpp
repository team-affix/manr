#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/boolean_bdd_synthesizer.hpp"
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

using test_bdd_synthesizer_t =
    boolean_bdd_synthesizer<NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// Every term written is appended to `written`, in order; the definition made is `made`.
struct BooleanBddSynthesizerTest : public ::testing::Test {
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_definition = make_primitive("and", 2);
    definition_t or_definition = make_primitive("or", 2);
    definition_t not_definition = make_primitive("not", 1);
    definition_t true_definition = make_primitive("true", 0);
    definition_t false_definition = make_primitive("false", 0);

    test_bdd_synthesizer_t sut{write_terms,    make_definition, make_name,       and_definition,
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

    static std::vector<bool> and_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = arguments.bits[0][row] && arguments.bits[1][row];
        return given;
    }

    static std::vector<bool> or_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = arguments.bits[0][row] || arguments.bits[1][row];
        return given;
    }

    static std::vector<bool> not_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = !arguments.bits[0][row];
        return given;
    }

    static std::vector<bool> true_rows(record&, size_t&, const columns& arguments) {
        return std::vector<bool>(arguments.row_count, true);
    }

    static std::vector<bool> false_rows(record&, size_t&, const columns& arguments) {
        return std::vector<bool>(arguments.row_count, false);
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
    static std::vector<bool> evaluate(const term& evaluated, const columns& inputs) {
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
        columns made{.row_count = rows.size(),
                     .bits = std::vector<std::vector<bool>>(input_count, std::vector<bool>(rows.size()))};
        for (size_t row = 0; row < rows.size(); ++row)
            for (size_t input = 0; input < input_count; ++input)
                made.bits[input][row] = rows[row].inputs[input];
        return made;
    }

    // The rows' outputs, one per row.
    static std::vector<bool> outputs_of(const std::vector<example>& rows) {
        std::vector<bool> outputs;
        for (const example& row : rows)
            outputs.push_back(row.output);
        return outputs;
    }

    static bool is_param(const term& checked, size_t index) {
        const term::param* param = std::get_if<term::param>(&checked.content);
        return param != nullptr && param->index == index;
    }

    static const term::call* as_call(const term& checked) {
        return std::get_if<term::call>(&checked.content);
    }

    static size_t count_nodes(const term& counted) {
        const term::call* call = std::get_if<term::call>(&counted.content);
        if (call == nullptr) return 1;
        size_t nodes = 1;
        for (const term& child : call->children)
            nodes += count_nodes(child);
        return nodes;
    }

    // Every row of a truth table over `input_count` bits, its output given by `target`.
    template<typename ITarget>
    static std::vector<example> make_table(size_t input_count, ITarget target) {
        std::vector<example> rows;
        for (uint64_t number = 0; number < (uint64_t{1} << input_count); ++number) {
            std::vector<bool> inputs;
            for (size_t bit = 0; bit < input_count; ++bit)
                inputs.push_back(((number >> bit) & 1) == 1);
            rows.push_back(example{.inputs = inputs, .output = target(inputs)});
        }
        return rows;
    }

    // Trees were written, and each gives every row's output.
    void expect_fits(const std::vector<example>& rows) {
        ASSERT_FALSE(written.empty());
        for (const term& tree : written)
            EXPECT_EQ(evaluate(tree, inputs_of(rows)), outputs_of(rows));
    }

    size_t count_smallest() const {
        size_t smallest = count_nodes(written.at(0));
        for (const term& tree : written)
            smallest = std::min(smallest, count_nodes(tree));
        return smallest;
    }

    // Whether a tree's first test is the input: `x`, `not x`, or either as the first child, down the first children.
    static bool tests_at_top(const term& tree, size_t input) {
        if (is_param(tree, input)) return true;
        const term::call* call = std::get_if<term::call>(&tree.content);
        if (call == nullptr || call->children.empty()) return false;
        return tests_at_top(call->children[0], input);
    }
};

}

TEST_F(BooleanBddSynthesizerTest, ReturnsTheDefinitionsMadeFromNewNamesAndTheWrittenExpressions) {
    // Only input 0 splits the rows, so one tree.
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f1"), expression_written)).WillOnce(Return(made));
    const std::vector<definition_t> synthesized =
        sut.synthesize(function_signature{.parameter_count = 2},
                       {example{.inputs = {true, false}, .output = true},
                        example{.inputs = {false, false}, .output = false}});
    EXPECT_EQ(synthesized, (std::vector<definition_t>{made}));
}

TEST_F(BooleanBddSynthesizerTest, ProposesOneTreeForEachInputThatSplitsTheRowsWithThatInputAtTheTop) {
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return (in[0] && in[1]) || in[2];
    });
    const std::vector<definition_t> synthesized = sut.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(synthesized.size(), 3u);
    expect_fits(rows);
    ASSERT_EQ(written.size(), 3u);
    for (size_t input = 0; input < 3; ++input)
        EXPECT_TRUE(tests_at_top(written[input], input)) << input;
}

TEST_F(BooleanBddSynthesizerTest, GivesFalseWhenThereAreNoRows) {
    sut.synthesize(function_signature{.parameter_count = 1}, {});
    ASSERT_EQ(written.size(), 1u);
    ASSERT_NE(as_call(written[0]), nullptr);
    EXPECT_EQ(as_call(written[0])->definition, false_definition);
}

TEST_F(BooleanBddSynthesizerTest, GivesTrueWhenEveryRowIsTrue) {
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {true, false}, .output = true},
                    example{.inputs = {false, true}, .output = true}});
    ASSERT_EQ(written.size(), 1u);
    ASSERT_NE(as_call(written[0]), nullptr);
    EXPECT_EQ(as_call(written[0])->definition, true_definition);
}

TEST_F(BooleanBddSynthesizerTest, GivesAnInputAloneWhenTheRowsCopyIt) {
    sut.synthesize(function_signature{.parameter_count = 2}, make_table(2, [](const std::vector<bool>& in) {
                       return static_cast<bool>(in[1]);
                   }));
    ASSERT_EQ(written.size(), 2u);
    EXPECT_TRUE(is_param(written[1], 1));
}

TEST_F(BooleanBddSynthesizerTest, GivesANegatedInputWhenTheRowsInvertIt) {
    sut.synthesize(function_signature{.parameter_count = 1}, make_table(1, [](const std::vector<bool>& in) {
                       return !in[0];
                   }));
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, not_definition);
    ASSERT_EQ(call->children.size(), 1u);
    EXPECT_TRUE(is_param(call->children[0], 0));
}

TEST_F(BooleanBddSynthesizerTest, FoldsAFalseSideIntoAnAnd) {
    sut.synthesize(function_signature{.parameter_count = 2}, make_table(2, [](const std::vector<bool>& in) {
                       return in[0] && in[1];
                   }));
    ASSERT_EQ(written.size(), 2u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, and_definition);
    EXPECT_EQ(count_nodes(written[0]), 3u);
}

TEST_F(BooleanBddSynthesizerTest, FoldsATrueSideIntoAnOr) {
    sut.synthesize(function_signature{.parameter_count = 2}, make_table(2, [](const std::vector<bool>& in) {
                       return in[0] || in[1];
                   }));
    ASSERT_EQ(written.size(), 2u);
    const term::call* call = as_call(written[0]);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, or_definition);
    EXPECT_EQ(count_nodes(written[0]), 3u);
}

TEST_F(BooleanBddSynthesizerTest, BelowTheTopSplitsOnTheInputThatTellsTheOutputsApartBest) {
    // Under input 0 the output is input 1, or input 2 when input 1 is false: on the high side input 1 alone decides.
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return in[0] && in[1];
    });
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_fits(rows);
    // With input 0 at the top: and(x0, x1), never testing input 2.
    EXPECT_EQ(count_nodes(written[0]), 3u);
}

TEST_F(BooleanBddSynthesizerTest, NeverTestsAnInputOnWhichEveryRowAgrees) {
    // Input 0 is true in every row, so the other side is unseen: the tree is input 1 alone.
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {true, false}, .output = false},
                    example{.inputs = {true, true}, .output = true}});
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_param(written[0], 1));
}

TEST_F(BooleanBddSynthesizerTest, GivesTheLikelierOutputForRowsThatDisagreeOnEqualInputs) {
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {true}, .output = true},
                    example{.inputs = {true}, .output = true},
                    example{.inputs = {true}, .output = false}});
    ASSERT_EQ(written.size(), 1u);
    ASSERT_NE(as_call(written[0]), nullptr);
    EXPECT_EQ(as_call(written[0])->definition, true_definition);
}

TEST_F(BooleanBddSynthesizerTest, FitsParityOfThree) {
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return (in[0] != in[1]) != in[2];
    });
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_fits(rows);
}

TEST_F(BooleanBddSynthesizerTest, FitsAMultiplexerWithATreeSmallerThanItsTruthTable) {
    // Input 0 selects input 1 or input 2.
    const std::vector<example> rows = make_table(3, [](const std::vector<bool>& in) {
        return in[0] ? static_cast<bool>(in[1]) : static_cast<bool>(in[2]);
    });
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    expect_fits(rows);
    // Input 0 at the top: or(and(x0, x1), and(not x0, x2)).
    EXPECT_EQ(count_nodes(written[0]), 8u);
    EXPECT_EQ(count_smallest(), 8u);
}

TEST_F(BooleanBddSynthesizerTest, FitsAPartialTable) {
    const std::vector<example> rows{example{.inputs = {true, false, true, false}, .output = true},
                                    example{.inputs = {false, false, true, true}, .output = false},
                                    example{.inputs = {true, true, false, false}, .output = false},
                                    example{.inputs = {false, true, true, true}, .output = true},
                                    example{.inputs = {true, true, true, true}, .output = true}};
    sut.synthesize(function_signature{.parameter_count = 4}, rows);
    expect_fits(rows);
}
