#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/boolean_random_synthesizer.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;

struct MockTransposeExamples {
    MOCK_METHOD(example_columns, transpose_examples, (const std::vector<example>&), (const));
};

struct MockMakeTerm {
    MOCK_METHOD(term, make_term, (size_t));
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

using test_random_synthesizer_t =
    boolean_random_synthesizer<NiceMock<MockTransposeExamples>, NiceMock<MockMakeTerm>, NiceMock<MockWriteTerms>,
                               NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// Every term written is appended to `written`, in order; the definition made is `made`. The transposer is a mock:
// each test prepares the columns it gives with `transposed`.
struct BooleanRandomSynthesizerTest : public ::testing::Test {
    NiceMock<MockTransposeExamples> transpose_examples;
    NiceMock<MockMakeTerm> make_term;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_definition = make_primitive("and", 2, &and_rows_of);
    definition_t not_definition = make_primitive("not", 1, &not_rows_of);
    definition_t failing_definition = make_primitive("failing", 1, &failing_rows_of);

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_primitive("made", 0, &not_rows_of);
    std::vector<term> written;

    // `and(x0, x1)` on all four rows of two inputs.
    std::vector<example> and_rows{example{.inputs = {false, false}, .output = false},
                                  example{.inputs = {false, true}, .output = false},
                                  example{.inputs = {true, false}, .output = false},
                                  example{.inputs = {true, true}, .output = true}};

    term x0 = term{.content = term::param{.index = 0}};
    term x1 = term{.content = term::param{.index = 1}};
    term and_x0_x1 = term{.content = term::call{.definition = and_definition, .children = {x0, x1}}};
    term and_x1_x0 = term{.content = term::call{.definition = and_definition, .children = {x1, x0}}};
    term not_x0 = term{.content = term::call{.definition = not_definition, .children = {x0}}};
    term failing_x0 = term{.content = term::call{.definition = failing_definition, .children = {x0}}};

    void SetUp() override {
        ON_CALL(make_name, make_name()).WillByDefault(Return("f3"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written.insert(written.end(), terms.begin(), terms.end());
                return expression_written;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }

    test_random_synthesizer_t make_sut(size_t random_terms) {
        return test_random_synthesizer_t(transpose_examples, make_term, write_terms, make_definition, make_name,
                                         random_terms);
    }

    // Makes the transposer give these rows by column, once.
    void transposed(const std::vector<example>& rows) {
        const size_t input_count = rows.empty() ? 0 : rows.front().inputs.size();
        example_columns seen{
            .inputs = columns{.row_count = rows.size(),
                              .bits = std::vector<std::vector<bool>>(input_count, std::vector<bool>(rows.size()))},
            .output = std::vector<bool>(rows.size())};
        for (size_t row = 0; row < rows.size(); ++row) {
            for (size_t input = 0; input < input_count; ++input)
                seen.inputs.bits[input][row] = rows[row].inputs[input];
            seen.output[row] = rows[row].output;
        }
        EXPECT_CALL(transpose_examples, transpose_examples(rows)).WillOnce(Return(seen));
    }

    static std::vector<bool> and_rows_of(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = arguments.bits[0][row] && arguments.bits[1][row];
        return given;
    }

    static std::vector<bool> not_rows_of(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = arguments.bits.empty() || !arguments.bits[0][row];
        return given;
    }

    static std::vector<bool> failing_rows_of(record&, size_t&, const columns&) {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
    }

    static definition_t make_primitive(const char* name, size_t parameter_count,
                                       function_definition::callable_t callable) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = callable, .expression = nullptr});
    }

    static bool is_call_of(const term& checked, const definition_t& expected) {
        const term::call* call = std::get_if<term::call>(&checked.content);
        return call != nullptr && call->definition == expected;
    }

    static bool is_param(const term& checked, size_t index) {
        const term::param* param = std::get_if<term::param>(&checked.content);
        return param != nullptr && param->index == index;
    }
};

}

TEST_F(BooleanRandomSynthesizerTest, MakesAsManyTermsAsItMayOverTheSignaturesInputs) {
    test_random_synthesizer_t sut = make_sut(3);
    transposed(and_rows);
    EXPECT_CALL(make_term, make_term(2u)).Times(3).WillRepeatedly(Return(not_x0));
    sut.synthesize(function_signature{.parameter_count = 2}, and_rows);
}

TEST_F(BooleanRandomSynthesizerTest, ReturnsTheDefinitionMadeFromTheNewNameAndTheWrittenTerm) {
    test_random_synthesizer_t sut = make_sut(1);
    transposed(and_rows);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(and_x0_x1));
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f3"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows), (std::vector<definition_t>{made}));
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_call_of(written[0], and_definition));
}

TEST_F(BooleanRandomSynthesizerTest, ProposesOnlyTheTermsThatFitEveryRowInTheOrderMade) {
    test_random_synthesizer_t sut = make_sut(4);
    transposed(and_rows);
    EXPECT_CALL(make_term, make_term(2u))
        .WillOnce(Return(not_x0))
        .WillOnce(Return(and_x1_x0))
        .WillOnce(Return(x0))
        .WillOnce(Return(and_x0_x1));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).size(), 2u);
    ASSERT_EQ(written.size(), 2u);
    const term::call& first = std::get<term::call>(written[0].content);
    EXPECT_EQ(first.definition, and_definition);
    EXPECT_TRUE(is_param(first.children[0], 1));
    const term::call& second = std::get<term::call>(written[1].content);
    EXPECT_EQ(second.definition, and_definition);
    EXPECT_TRUE(is_param(second.children[0], 0));
}

TEST_F(BooleanRandomSynthesizerTest, ProposesNothingWhenNoTermFits) {
    test_random_synthesizer_t sut = make_sut(2);
    transposed(and_rows);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(not_x0));
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}

TEST_F(BooleanRandomSynthesizerTest, ProposesNoTermThatFitsSomeRowsButNotAll) {
    // x0 gives the first three rows of `and`, not the last.
    test_random_synthesizer_t sut = make_sut(1);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {true, false}, .output = false}};
    transposed(rows);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(x0));
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanRandomSynthesizerTest, EvaluatesANestedTermOnEveryRow) {
    // not(and(x0, x1)) is nand: true on every row but the last.
    test_random_synthesizer_t sut = make_sut(1);
    const term nand = term{.content = term::call{.definition = not_definition, .children = {and_x0_x1}}};
    const std::vector<example> rows{example{.inputs = {false, false}, .output = true},
                                    example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {true, true}, .output = false}};
    transposed(rows);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(nand));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, rows).size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_call_of(written[0], not_definition));
}

TEST_F(BooleanRandomSynthesizerTest, TransposesTheRowsOnceForEveryTerm) {
    test_random_synthesizer_t sut = make_sut(3);
    transposed(and_rows);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(and_x0_x1));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).size(), 3u);
}

TEST_F(BooleanRandomSynthesizerTest, TriesTermsOnTheRowsAsTransposed) {
    // By the transposer's columns, x1 alone gives the outputs.
    test_random_synthesizer_t sut = make_sut(1);
    const example_columns seen{
        .inputs = columns{.row_count = 3, .bits = {{false, false, false}, {true, false, true}}},
        .output = {true, false, true}};
    EXPECT_CALL(transpose_examples, transpose_examples(and_rows)).WillOnce(Return(seen));
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(x1));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).size(), 1u);
}

TEST_F(BooleanRandomSynthesizerTest, ProposesATermThatFitsTheOnlyRowsSeen) {
    // x0 is not `and`, but on these two rows it gives the same bits.
    test_random_synthesizer_t sut = make_sut(1);
    const std::vector<example> rows{example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    transposed(rows);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(x0));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, rows).size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_param(written[0], 0));
}

TEST_F(BooleanRandomSynthesizerTest, SkipsATermWhoseDefinitionFails) {
    test_random_synthesizer_t sut = make_sut(2);
    const std::vector<example> rows{example{.inputs = {false}, .output = true},
                                    example{.inputs = {true}, .output = false}};
    transposed(rows);
    EXPECT_CALL(make_term, make_term(1u)).WillOnce(Return(failing_x0)).WillOnce(Return(not_x0));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1}, rows).size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_call_of(written[0], not_definition));
}

TEST_F(BooleanRandomSynthesizerTest, MakesNoTermWhenItMayMakeNone) {
    test_random_synthesizer_t sut = make_sut(0);
    EXPECT_CALL(make_term, make_term(_)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}
