#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "synthesizers/boolean_helper_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using definition_t = std::shared_ptr<const function_definition>;
using wirings_t = std::vector<std::vector<size_t>>;

struct MockTransposeExamples {
    MOCK_METHOD(example_columns, transpose_examples, (const std::vector<example>&), (const));
};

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

struct MockDrawWirings {
    MOCK_METHOD(wirings_t, draw_wirings, (size_t, size_t, size_t), (const));
};

using test_helper_synthesizer_t =
    boolean_helper_synthesizer<NiceMock<MockTransposeExamples>, NiceMock<MockGetDefinitions>, NiceMock<MockWriteTerms>,
                               NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>, NiceMock<MockDrawWirings>>;

// Helpers have an expression; primitives do not. Every term written is appended to `written`, in order. The
// transposer is a mock: each test prepares the columns it gives with `transposed`.
struct BooleanHelperSynthesizerTest : public ::testing::Test {
    NiceMock<MockTransposeExamples> transpose_examples;
    NiceMock<MockGetDefinitions> get_definitions;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockDrawWirings> draw_wirings;

    definition_t and_primitive = make_definition_of("and", 2, &and_rows, false);
    definition_t and_helper = make_definition_of("f_and", 2, &and_rows, true);
    definition_t xor_helper = make_definition_of("f_xor", 2, &xor_rows, true);
    definition_t identity_helper = make_definition_of("f_id", 1, &identity_rows, true);
    definition_t other_identity_helper = make_definition_of("f_id2", 1, &identity_rows, true);
    std::vector<definition_t> vocabulary;

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_definition_of("made", 0, &identity_rows, false);
    std::vector<term> written;

    // x1 alone, on all four rows of two inputs.
    std::vector<example> second_input_rows{example{.inputs = {false, false}, .output = false},
                                           example{.inputs = {false, true}, .output = true},
                                           example{.inputs = {true, false}, .output = false},
                                           example{.inputs = {true, true}, .output = true}};
    // x0 xor x1, on all four rows of two inputs.
    std::vector<example> xor_rows_of_two{example{.inputs = {false, false}, .output = false},
                                         example{.inputs = {false, true}, .output = true},
                                         example{.inputs = {true, false}, .output = true},
                                         example{.inputs = {true, true}, .output = false}};

    void SetUp() override {
        ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(vocabulary));
        ON_CALL(make_name, make_name()).WillByDefault(Return("f9"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written.insert(written.end(), terms.begin(), terms.end());
                return expression_written;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
        // By default every wiring in counting order, the first param fastest, as many as the most asks for.
        ON_CALL(draw_wirings, draw_wirings(_, _, _))
            .WillByDefault([](size_t param_count, size_t input_count, size_t max_wirings) {
                wirings_t wirings;
                std::vector<size_t> wiring(param_count, 0);
                for (bool more = input_count > 0 || param_count == 0; more && wirings.size() < max_wirings;) {
                    wirings.push_back(wiring);
                    size_t place = 0;
                    while (place < wiring.size() && ++wiring[place] == input_count)
                        wiring[place++] = 0;
                    more = place < wiring.size();
                }
                return wirings;
            });
    }

    test_helper_synthesizer_t make_sut(size_t max_wirings) {
        return test_helper_synthesizer_t(transpose_examples, get_definitions, write_terms, make_definition, make_name,
                                         draw_wirings, max_wirings);
    }

    // Makes the transposer give these rows by column, once.
    void transposed(const std::vector<example>& rows) {
        const size_t input_count = rows.empty() ? 0 : rows.front().inputs.size();
        std::vector<std::vector<bool>> bits(input_count, std::vector<bool>(rows.size()));
        std::vector<bool> output(rows.size());
        for (size_t row = 0; row < rows.size(); ++row) {
            for (size_t input = 0; input < input_count; ++input)
                bits[input][row] = rows[row].inputs[input];
            output[row] = rows[row].output;
        }
        example_columns seen{.inputs = columns{.row_count = rows.size(), .bits = {}},
                             .output = bit_column::pack(output)};
        for (const std::vector<bool>& column : bits)
            seen.inputs.bits.push_back(bit_column::pack(column));
        EXPECT_CALL(transpose_examples, transpose_examples(rows)).WillOnce(Return(seen));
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

    static bit_column xor_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) != bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column identity_rows(record&, size_t&, const columns& arguments) {
        return arguments.bits.empty() ? bit_column::fill(arguments.row_count, false) : arguments.bits[0];
    }

    static definition_t make_definition_of(const char* name, size_t parameter_count,
                                           function_definition::callable_t callable, bool helper) {
        std::shared_ptr<expression> syntax =
            helper ? std::make_shared<expression>(
                         expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}})
                   : nullptr;
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = callable, .expression = syntax});
    }

    // The wired inputs of the written term at `position` when it is a call of `expected`, or nothing otherwise.
    std::vector<size_t> find_wiring(size_t position, const definition_t& expected) {
        if (position >= written.size()) return {};
        const term::call* call = std::get_if<term::call>(&written[position].content);
        if (call == nullptr || call->definition != expected) return {};
        std::vector<size_t> wiring;
        for (const term& child : call->children)
            wiring.push_back(std::get<term::param>(child.content).index);
        return wiring;
    }
};

}

TEST_F(BooleanHelperSynthesizerTest, ReturnsTheDefinitionMadeFromTheNewNameAndTheWrittenCall) {
    vocabulary = {identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f9"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows),
              (std::vector<definition_t>{made}));
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanHelperSynthesizerTest, SkipsPrimitives) {
    vocabulary = {and_primitive};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).empty());
}

TEST_F(BooleanHelperSynthesizerTest, ProposesHelpersWithFewerParamsFirst) {
    // `f_and(x1, x1)` fits too, but `f_id` takes fewer params.
    vocabulary = {and_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).size(), 2u);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
    EXPECT_EQ(find_wiring(1, and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesHelpersWithAsManyParamsInVocabularyOrder) {
    vocabulary = {and_primitive, other_identity_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, other_identity_helper), (std::vector<size_t>{1}));
    EXPECT_EQ(find_wiring(1, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanHelperSynthesizerTest, WiresOneInputToSeveralParams) {
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesEveryFittingWiringInCountingOrder) {
    // Wirings count with the first param fastest: (0, 0), (1, 0), (0, 1), ... and xor fits both (1, 0) and (0, 1).
    vocabulary = {xor_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(xor_rows_of_two);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two).size(), 2u);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, xor_helper), (std::vector<size_t>{1, 0}));
    EXPECT_EQ(find_wiring(1, xor_helper), (std::vector<size_t>{0, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNothingWhenNoWiringFits) {
    vocabulary = {and_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = true},
                                    example{.inputs = {true, true}, .output = false}};
    transposed(rows);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNoHelperThatFitsSomeRowsButNotAll) {
    // `f_id(x1)` gives the first three rows but not the last; `f_id(x0)` gives the last but not the first three.
    vocabulary = {identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {true, false}, .output = true}};
    transposed(rows);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNoHelperThatMissesOnlyOneRowInTheMiddle) {
    vocabulary = {xor_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    std::vector<example> rows = xor_rows_of_two;
    rows[2].output = false;
    transposed(rows);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanHelperSynthesizerTest, TriesTheHelperOnTheRowsAsTransposed) {
    // The transposer is the one source of the rows: by its columns, x0 alone gives the outputs.
    vocabulary = {identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    const example_columns seen{
        .inputs = columns{.row_count = 3,
                          .bits = {bit_column::pack({true, false, true}), bit_column::pack({false, false, false})}},
        .output = bit_column::pack({true, false, true})};
    EXPECT_CALL(transpose_examples, transpose_examples(second_input_rows)).WillOnce(Return(seen));
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{0}));
}

TEST_F(BooleanHelperSynthesizerTest, CallsTheHelperOnEveryRowAtOnce) {
    std::vector<size_t> row_counts;
    const definition_t counting = make_definition_of(
        "f_count", 1,
        [&row_counts](record&, size_t&, const columns& arguments) {
            row_counts.push_back(arguments.row_count);
            return arguments.bits[0];
        },
        true);
    vocabulary = {counting};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(row_counts, (std::vector<size_t>{4, 4}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNothingOnceItHasTriedAsManyWiringsAsItMay) {
    // `f_and(x1, x1)` is the fourth wiring.
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(3);
    transposed(second_input_rows);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).empty());
}

TEST_F(BooleanHelperSynthesizerTest, ProposesAWiringTriedJustWithinTheLimit) {
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(4);
    transposed(second_input_rows);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows),
              (std::vector<definition_t>{made}));
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesOnlyTheFitsTriedWithinTheLimit) {
    // xor fits the second and third wirings; a limit of two tries only the first of them.
    vocabulary = {xor_helper};
    test_helper_synthesizer_t sut = make_sut(2);
    transposed(xor_rows_of_two);
    sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, xor_helper), (std::vector<size_t>{1, 0}));
}

TEST_F(BooleanHelperSynthesizerTest, EachHelperIsTriedOnTheWiringsDrawnForItAlone) {
    // Three wirings each: `f_id` fits none, and `f_and` fits its second and third, `f_and(x1, x0)` and `f_and(x0, x1)`.
    vocabulary = {and_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(3);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {true, false}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    transposed(rows);
    EXPECT_CALL(draw_wirings, draw_wirings(1u, 2u, 3u));
    EXPECT_CALL(draw_wirings, draw_wirings(2u, 2u, 3u));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, rows).size(), 2u);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, and_helper), (std::vector<size_t>{1, 0}));
    EXPECT_EQ(find_wiring(1, and_helper), (std::vector<size_t>{0, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, TriesExactlyTheWiringsDrawn) {
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {true, false}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    transposed(rows);
    EXPECT_CALL(draw_wirings, draw_wirings(2u, 2u, k_boolean_default_max_wirings))
        .WillOnce(Return(wirings_t{{0, 1}}));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, rows).size(), 1u);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, and_helper), (std::vector<size_t>{0, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNothingWithoutInputs) {
    vocabulary = {identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    const std::vector<example> rows{example{.inputs = {}, .output = true}};
    ON_CALL(transpose_examples, transpose_examples(_))
        .WillByDefault(Return(
            example_columns{.inputs = columns{.row_count = 1, .bits = {}}, .output = bit_column::pack({true})}));
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 0}, rows).empty());
}

TEST_F(BooleanHelperSynthesizerTest, SkipsAWiringOnWhichTheHelperFails) {
    const definition_t failing = make_definition_of(
        "f_fail", 1,
        [](record&, size_t&, const columns&) -> bit_column {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        true);
    vocabulary = {failing, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    transposed(second_input_rows);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
}
