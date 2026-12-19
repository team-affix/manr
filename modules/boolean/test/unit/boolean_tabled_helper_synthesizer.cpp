#include <cstddef>
#include <limits>
#include <stdexcept>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "synthesizers/boolean_tabled_helper_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

using definition_t = std::shared_ptr<const function_definition>;
using wirings_t = std::vector<std::vector<size_t>>;

struct MockEvaluatePlainly {
    MOCK_METHOD(std::vector<bool>, evaluate, (const expression&, const std::vector<bool>&), (const));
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

struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

using test_tabled_helper_synthesizer_t =
    boolean_tabled_helper_synthesizer<NiceMock<MockGetDefinitions>, NiceMock<MockWriteTerms>,
                                      NiceMock<MockEvaluatePlainly>, NiceMock<MockMakeDefinition>,
                                      NiceMock<MockMakeName>, NiceMock<MockDrawWirings>, NiceMock<MockReadBit>>;

// One call a helper was given: its name and the columns it was called on.
struct helper_call {
    std::string name;
    columns arguments;
};

// A proposed call: the helper and its wired inputs.
struct proposed_call {
    definition_t definition;
    std::vector<size_t> wiring;
    bool operator==(const proposed_call&) const = default;
};

// Helpers have an expression; primitives do not. Every helper records each call it is given in `calls`, and every
// term written is appended to `written`, in order. The plain evaluator is a mock that, by default, calls the helper of
// the vocabulary whose expression it is given on the one row of its arguments, so each row it evaluates is recorded as
// a call of one row.
struct BooleanTabledHelperSynthesizerTest : public ::testing::Test {
    NiceMock<MockGetDefinitions> get_definitions;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockEvaluatePlainly> evaluate_plainly;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockDrawWirings> draw_wirings;
    NiceMock<MockReadBit> read_bit;

    std::vector<helper_call> calls;

    definition_t and_primitive = make_recorded("and", 2, &and_rows, false);
    definition_t and_helper = make_recorded("f_and", 2, &and_rows, true);
    definition_t xor_helper = make_recorded("f_xor", 2, &xor_rows, true);
    // a and not b: its params do not commute.
    definition_t and_not_helper = make_recorded("f_and_not", 2, &and_not_rows, true);
    // if a then b else c: every param plays its own part.
    definition_t choose_helper = make_recorded("f_choose", 3, &choose_rows, true);
    definition_t identity_helper = make_recorded("f_id", 1, &identity_rows, true);
    definition_t other_identity_helper = make_recorded("f_id2", 1, &identity_rows, true);
    definition_t failing_helper = make_recorded("f_fail", 1, &failing_rows, true);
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
    // x0 and x1, on all four rows of two inputs.
    std::vector<example> and_rows_of_two{example{.inputs = {false, false}, .output = false},
                                         example{.inputs = {false, true}, .output = false},
                                         example{.inputs = {true, false}, .output = false},
                                         example{.inputs = {true, true}, .output = true}};

    void SetUp() override {
        ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(vocabulary));
        ON_CALL(make_name, make_name()).WillByDefault(Return("f9"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault([this](size_t, const std::vector<term>& terms) {
                written.insert(written.end(), terms.begin(), terms.end());
                return expression_written;
            });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
        ON_CALL(evaluate_plainly, evaluate(_, _))
            .WillByDefault([this](const expression& e, const std::vector<bool>& arguments) {
                columns row{.row_count = 1, .bits = {}};
                for (const bool argument : arguments)
                    row.bits.push_back(bit_column::pack({argument}));
                record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
                size_t remaining_steps = std::numeric_limits<size_t>::max();
                return std::vector<bool>{bit_at(find_helper(e).callable(scratch, remaining_steps, row), 0)};
            });
        // By default the bit is read for real.
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
        });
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

    test_tabled_helper_synthesizer_t make_sut(size_t max_wirings, size_t max_tabled_params) {
        return test_tabled_helper_synthesizer_t(get_definitions, write_terms, evaluate_plainly, make_definition,
                                                make_name, draw_wirings, read_bit, max_wirings, max_tabled_params);
    }

    // Expects the plain evaluator never to be called.
    void not_evaluated_plainly() { EXPECT_CALL(evaluate_plainly, evaluate(_, _)).Times(0); }

    // The helper of the vocabulary whose expression this is.
    const function_definition& find_helper(const expression& e) const {
        for (const definition_t& definition : vocabulary)
            if (definition->expression.get() == &e) return *definition;
        throw std::logic_error("no helper has this expression");
    }

    // Every setting of `input_count` inputs, input `i` being bit `i` of the row number, giving `output_of(row)`.
    static std::vector<example> make_all_rows(size_t input_count, const std::vector<bool>& outputs) {
        std::vector<example> rows;
        for (size_t row = 0; row < (size_t{1} << input_count); ++row) {
            std::vector<bool> inputs(input_count);
            for (size_t input = 0; input < input_count; ++input)
                inputs[input] = ((row >> input) & 1) == 1;
            rows.push_back(example{.inputs = inputs, .output = outputs[row]});
        }
        return rows;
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

    static bit_column and_not_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) && !bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column choose_rows(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] =
                bit_at(arguments.bits[0], row) ? bit_at(arguments.bits[1], row) : bit_at(arguments.bits[2], row);
        return bit_column::pack(given);
    }

    static bit_column identity_rows(record&, size_t&, const columns& arguments) {
        return arguments.bits.empty() ? bit_column::fill(arguments.row_count, false) : arguments.bits[0];
    }

    static bit_column failing_rows(record&, size_t&, const columns&) {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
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

    // A definition that records each call in `calls` and then runs `inner`.
    definition_t make_recorded(const char* name, size_t parameter_count, function_definition::callable_t inner,
                               bool helper) {
        const std::string recorded_name = name;
        return make_definition_of(
            name, parameter_count,
            [this, recorded_name, inner](record& owner, size_t& remaining_steps, const columns& arguments) {
                calls.push_back(helper_call{.name = recorded_name, .arguments = arguments});
                return inner(owner, remaining_steps, arguments);
            },
            helper);
    }

    // The calls given to the helper named `name`, by their row counts.
    std::vector<size_t> find_row_counts(const std::string& name) {
        std::vector<size_t> row_counts;
        for (const helper_call& call : calls)
            if (call.name == name) row_counts.push_back(call.arguments.row_count);
        return row_counts;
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

    // Every written call, in order.
    std::vector<proposed_call> find_proposed() {
        std::vector<proposed_call> proposed;
        for (const term& written_term : written) {
            const term::call& call = std::get<term::call>(written_term.content);
            std::vector<size_t> wiring;
            for (const term& child : call.children)
                wiring.push_back(std::get<term::param>(child.content).index);
            proposed.push_back(proposed_call{.definition = call.definition, .wiring = wiring});
        }
        return proposed;
    }
};

}

// Ported from the per-wiring synthesizer, on the tabled path.

TEST_F(BooleanTabledHelperSynthesizerTest, ReturnsTheDefinitionMadeFromTheNewNameAndTheWrittenCall) {
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    not_evaluated_plainly();
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f9"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows),
              (std::vector<definition_t>{made}));
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, SkipsPrimitives) {
    vocabulary = {and_primitive};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    not_evaluated_plainly();
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).empty());
    EXPECT_TRUE(calls.empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, SkipsPrimitivesOnThePerWiringPath) {
    vocabulary = {and_primitive, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_TRUE(find_row_counts("and").empty());
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesHelpersWithFewerParamsFirst) {
    // `f_and(x1, x1)` fits too, but `f_id` takes fewer params.
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).size(), 2u);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
    EXPECT_EQ(find_wiring(1, and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, MakesTablesInTheOrderItProposes) {
    vocabulary = {choose_helper, and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(calls.size(), 3u);
    EXPECT_EQ(calls[0].name, "f_id");
    EXPECT_EQ(calls[1].name, "f_and");
    EXPECT_EQ(calls[2].name, "f_choose");
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesHelpersWithAsManyParamsInVocabularyOrder) {
    vocabulary = {and_primitive, other_identity_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, other_identity_helper), (std::vector<size_t>{1}));
    EXPECT_EQ(find_wiring(1, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, WiresOneInputToSeveralParams) {
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesEveryFittingWiringInCountingOrder) {
    // Wirings count with the first param fastest: (0, 0), (1, 0), (0, 1), ... and xor fits both (1, 0) and (0, 1).
    vocabulary = {xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two).size(), 2u);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_EQ(find_wiring(0, xor_helper), (std::vector<size_t>{1, 0}));
    EXPECT_EQ(find_wiring(1, xor_helper), (std::vector<size_t>{0, 1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNothingWhenNoWiringFits) {
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = true},
                                    example{.inputs = {true, true}, .output = false}};
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNoHelperThatFitsSomeRowsButNotAll) {
    // `f_id(x1)` gives the first three rows but not the last; `f_id(x0)` gives the last but not the first three.
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = true},
                                    example{.inputs = {true, true}, .output = true},
                                    example{.inputs = {true, false}, .output = true}};
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNoHelperThatMissesOnlyOneRowInTheMiddle) {
    vocabulary = {xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    std::vector<example> rows = xor_rows_of_two;
    rows[2].output = false;
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNoHelperThatMissesOnlyTheLastRow) {
    vocabulary = {xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    std::vector<example> rows = xor_rows_of_two;
    rows[3].output = true;
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNoHelperThatMissesOnlyTheLastRowOnThePerWiringPath) {
    vocabulary = {xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    std::vector<example> rows = xor_rows_of_two;
    rows[3].output = true;
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, EvaluatesTheHelperPlainlyOnEachRowsWiredInputsOnThePerWiringPath) {
    // x0 is false, false on the first two rows, where x0 alone gets the second wrong; x1 is false, true, false, true.
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    const expression& helper = *identity_helper->expression;
    {
        InSequence order;
        EXPECT_CALL(evaluate_plainly, evaluate(Ref(helper), std::vector<bool>{false})).Times(3);
        EXPECT_CALL(evaluate_plainly, evaluate(Ref(helper), std::vector<bool>{true}));
        EXPECT_CALL(evaluate_plainly, evaluate(Ref(helper), std::vector<bool>{false}));
        EXPECT_CALL(evaluate_plainly, evaluate(Ref(helper), std::vector<bool>{true}));
    }
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{identity_helper, {1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, LooksTheRowsThemselvesUpOnTheTabledPath) {
    // The rows are read as given: x1 alone gives the outputs.
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    not_evaluated_plainly();
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, StopsEachWiringAtTheFirstRowItGetsWrongOnThePerWiringPath) {
    // x0 alone gets the second row wrong; x1 alone gets every row right.
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_row_counts("f_id"), (std::vector<size_t>(6, 1)));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNothingOnceItHasTriedAsManyWiringsAsItMay) {
    // `f_and(x1, x1)` is the fourth wiring.
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(3, k_boolean_default_max_tabled_params);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesAWiringTriedJustWithinTheLimit) {
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(4, k_boolean_default_max_tabled_params);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows),
              (std::vector<definition_t>{made}));
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesOnlyTheFitsTriedWithinTheLimit) {
    // xor fits the second and third wirings; a limit of two tries only the first of them.
    vocabulary = {xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(2, k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, xor_helper), (std::vector<size_t>{1, 0}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesOnlyTheFitsTriedWithinTheLimitOnThePerWiringPath) {
    vocabulary = {xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(2, 0);
    sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, xor_helper), (std::vector<size_t>{1, 0}));
    // (0, 0) gets the second row wrong; (1, 0) gets all four right.
    EXPECT_EQ(find_row_counts("f_xor"), (std::vector<size_t>(6, 1)));
}

TEST_F(BooleanTabledHelperSynthesizerTest, EachHelperIsTriedOnTheWiringsDrawnForItAlone) {
    // Three wirings each: `f_id` fits none, and `f_and` fits its second and third, `f_and(x1, x0)` and `f_and(x0, x1)`.
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(3, k_boolean_default_max_tabled_params);
    EXPECT_CALL(draw_wirings, draw_wirings(1u, 2u, 3u));
    EXPECT_CALL(draw_wirings, draw_wirings(2u, 2u, 3u));
    sut.synthesize(function_signature{.parameter_count = 2}, and_rows_of_two);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_helper, {1, 0}}, {and_helper, {0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, EachHelperIsTriedOnTheWiringsDrawnForItAloneOnThePerWiringPath) {
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(3, 0);
    sut.synthesize(function_signature{.parameter_count = 2}, and_rows_of_two);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_helper, {1, 0}}, {and_helper, {0, 1}}}));
    // (0, 0) gets the third row wrong; (1, 0) and (0, 1) get all four right.
    EXPECT_EQ(find_row_counts("f_and"), (std::vector<size_t>(11, 1)));
}

TEST_F(BooleanTabledHelperSynthesizerTest, TriesExactlyTheWiringsDrawn) {
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    EXPECT_CALL(draw_wirings, draw_wirings(2u, 2u, k_boolean_default_max_tabled_wirings))
        .WillOnce(Return(wirings_t{{0, 1}}));
    sut.synthesize(function_signature{.parameter_count = 2}, and_rows_of_two);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_helper, {0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, AHelperWithNoWiringDrawnIsNeitherTabledNorCalled) {
    // `f_and` is too large for a table, so it would be evaluated on each row, but no wiring is drawn for it.
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 1);
    ON_CALL(draw_wirings, draw_wirings(2u, _, _)).WillByDefault(Return(wirings_t{}));
    not_evaluated_plainly();
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_TRUE(find_row_counts("f_and").empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, CallsNoHelperWhenItMayTryNoWiring) {
    vocabulary = {identity_helper, and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(0, 0);
    not_evaluated_plainly();
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows).empty());
    EXPECT_TRUE(calls.empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNothingWithoutInputs) {
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {}, .output = true}};
    not_evaluated_plainly();
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 0}, rows).empty());
    EXPECT_TRUE(calls.empty());
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesNothingWithoutInputsOnThePerWiringPath) {
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    const std::vector<example> rows{example{.inputs = {}, .output = true}};
    not_evaluated_plainly();
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 0}, rows).empty());
    EXPECT_TRUE(calls.empty());
}

// The table.

TEST_F(BooleanTabledHelperSynthesizerTest, CallsTheHelperOnceOnEverySettingOfItsParams) {
    // Row `r` of the table call sets param `p` to bit `p` of `r`.
    vocabulary = {choose_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0].arguments,
              (columns{.row_count = 8,
                       .bits = {bit_column::pack({false, true, false, true, false, true, false, true}),
                                bit_column::pack({false, false, true, true, false, false, true, true}),
                                bit_column::pack({false, false, false, false, true, true, true, true})}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, CallsAHelperOfOneParamOnBothSettings) {
    vocabulary = {identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 3}, make_all_rows(3, {0, 0, 1, 1, 0, 0, 1, 1}));
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0].arguments, (columns{.row_count = 2, .bits = {bit_column::pack({false, true})}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, MakesATableOfAsManyParamsAsItMay) {
    vocabulary = {choose_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 3);
    not_evaluated_plainly();
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_row_counts("f_choose"), (std::vector<size_t>{8}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, MakesOneTablePerHelperPerSynthesis) {
    // Twenty-seven wirings of three inputs to three params, one call; a second synthesis makes the table again.
    vocabulary = {choose_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    not_evaluated_plainly();
    const std::vector<example> rows = make_all_rows(3, {0, 1, 0, 1, 0, 1, 0, 1});
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(find_row_counts("f_choose"), (std::vector<size_t>{8}));
    EXPECT_EQ(find_row_counts("f_id"), (std::vector<size_t>{2}));
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(find_row_counts("f_choose"), (std::vector<size_t>{8, 8}));
    EXPECT_EQ(find_row_counts("f_id"), (std::vector<size_t>{2, 2}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, EvaluatesNothingPlainlyWhenEveryHelperIsTabled) {
    vocabulary = {and_helper, xor_helper, identity_helper, choose_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    not_evaluated_plainly();
    sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two);
    EXPECT_EQ(calls.size(), 4u);
}

TEST_F(BooleanTabledHelperSynthesizerTest, ReadsTheWiredInputsInParamOrderOnTheTabledPath) {
    // x2 and not x0, on all eight rows of three inputs: only `f_and_not(x2, x0)`.
    vocabulary = {and_not_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 3}, make_all_rows(3, {0, 0, 0, 0, 1, 0, 1, 0}));
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_not_helper, {2, 0}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ReadsTheWiredInputsInParamOrderOnThePerWiringPath) {
    vocabulary = {and_not_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    const std::vector<example> rows = make_all_rows(3, {0, 0, 0, 0, 1, 0, 1, 0});
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_not_helper, {2, 0}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, WiresEveryParamOfThreeToItsOwnInputOnTheTabledPath) {
    // if x2 then x0 else x1, on all eight rows of three inputs: only `f_choose(x2, x0, x1)`.
    vocabulary = {choose_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 3}, make_all_rows(3, {0, 0, 1, 1, 0, 1, 0, 1}));
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{choose_helper, {2, 0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, WiresEveryParamOfThreeToItsOwnInputOnThePerWiringPath) {
    vocabulary = {choose_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 2);
    const std::vector<example> rows = make_all_rows(3, {0, 0, 1, 1, 0, 1, 0, 1});
    sut.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{choose_helper, {2, 0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, LooksUpDuplicateInputsOnTheTabledPath) {
    // x1 and not x1 is false on every row, as is x0 and not x0; nothing else of `f_and_not` is.
    vocabulary = {and_not_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, make_all_rows(2, {0, 0, 0, 0}));
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_not_helper, {0, 0}}, {and_not_helper, {1, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, LooksUpDuplicateInputsAmongOthersOnTheTabledPath) {
    // if x1 then x1 else x0 is x0 or x1, and so is if x0 then x0 else x1, which comes later in counting order.
    vocabulary = {choose_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, make_all_rows(2, {0, 1, 1, 1}));
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{choose_helper, {1, 1, 0}}, {choose_helper, {0, 0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesTheSameWiringsOnBothPaths) {
    // x0 and x2 over a vocabulary of every shape; the second synthesizer makes no table.
    vocabulary = {choose_helper, and_primitive, xor_helper, and_not_helper, identity_helper, and_helper};
    const std::vector<example> rows = make_all_rows(3, {0, 0, 0, 0, 0, 1, 0, 1});
    test_tabled_helper_synthesizer_t tabled = make_sut(k_boolean_default_max_tabled_wirings,
                                                       k_boolean_default_max_tabled_params);
    tabled.synthesize(function_signature{.parameter_count = 3}, rows);
    const std::vector<proposed_call> tabled_proposed = find_proposed();
    written.clear();
    test_tabled_helper_synthesizer_t per_wiring = make_sut(k_boolean_default_max_tabled_wirings, 0);
    per_wiring.synthesize(function_signature{.parameter_count = 3}, rows);
    EXPECT_EQ(find_proposed(), tabled_proposed);
    EXPECT_EQ(tabled_proposed,
              (std::vector<proposed_call>{{and_helper, {2, 0}}, {and_helper, {0, 2}}, {choose_helper, {0, 2, 0}},
                                          {choose_helper, {2, 0, 2}}}));
}

// The per-wiring path.

TEST_F(BooleanTabledHelperSynthesizerTest, FitsAHelperOfTooManyParamsPerWiring) {
    // With a table of one param at most, `f_and` is evaluated on the rows of each of its four wirings: (0, 0), (1, 0)
    // and (0, 1) get the second row wrong, and (1, 1) gets all four right.
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 1);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_row_counts("f_id"), (std::vector<size_t>{2}));
    EXPECT_EQ(find_row_counts("f_and"), (std::vector<size_t>(10, 1)));
    EXPECT_EQ(find_proposed(),
              (std::vector<proposed_call>{{identity_helper, {1}}, {and_helper, {1, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesTheFittingWiringsOfEveryHelperOfTooManyParams) {
    vocabulary = {and_helper, xor_helper, identity_helper, other_identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    sut.synthesize(function_signature{.parameter_count = 2}, xor_rows_of_two);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{xor_helper, {1, 0}}, {xor_helper, {0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, FitsAgainOnEverySynthesisOnThePerWiringPath) {
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_helper, {1, 1}}, {and_helper, {1, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, FallsBackWhenTheTableCallFails) {
    // The helper is abandoned on the four settings of its params but not on one row; it still fits per wiring: (0, 0),
    // (1, 0) and (0, 1) get all three rows right, and (1, 1) gets the second wrong.
    const definition_t untabled_and = make_recorded(
        "f_untabled_and", 2,
        [](record& owner, size_t& remaining_steps, const columns& arguments) -> bit_column {
            if (arguments.row_count == 4)
                throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
            return and_rows(owner, remaining_steps, arguments);
        },
        true);
    vocabulary = {untabled_and};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    std::vector<size_t> row_counts(12, 1);
    row_counts.front() = 4;
    EXPECT_EQ(find_row_counts("f_untabled_and"), row_counts);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{
                                   {untabled_and, {0, 0}}, {untabled_and, {1, 0}}, {untabled_and, {0, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, FitsSeveralHelpersWhoseTableCallFailsPerWiring) {
    // `f_fail` fails on its table and then on the first row of each of its two wirings.
    vocabulary = {failing_helper, identity_helper, xor_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 1);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_row_counts("f_fail"), (std::vector<size_t>{2, 1, 1}));
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{identity_helper, {1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, SkipsAWiringOnWhichTheHelperFails) {
    vocabulary = {failing_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(find_wiring(0, identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, SkipsOnlyTheWiringOnWhichTheHelperFails) {
    // x0 and x1 on three rows, which (1, 0), (0, 1) and (1, 1) fit; the helper is abandoned when it is given false
    // and then true, which (1, 0) gives it on the second row and no other wiring gives it. (0, 0) gets the second row
    // wrong.
    const definition_t picky_and = make_recorded(
        "f_picky_and", 2,
        [](record& owner, size_t& remaining_steps, const columns& arguments) -> bit_column {
            if (!bit_at(arguments.bits[0], 0) && bit_at(arguments.bits[1], 0))
                throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
            return and_rows(owner, remaining_steps, arguments);
        },
        true);
    vocabulary = {picky_and};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    const std::vector<example> rows{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {true, false}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    sut.synthesize(function_signature{.parameter_count = 2}, rows);
    EXPECT_EQ(find_row_counts("f_picky_and"), (std::vector<size_t>(10, 1)));
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{picky_and, {0, 1}}, {picky_and, {1, 1}}}));
}

// No rows.

TEST_F(BooleanTabledHelperSynthesizerTest, NoRowsAreNeverTabledSinceATableWouldCostMoreThanTheCalls) {
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, {}).size(), 6u);
    EXPECT_EQ(find_proposed(),
              (std::vector<proposed_call>{{identity_helper, {0}}, {identity_helper, {1}}, {and_helper, {0, 0}},
                                          {and_helper, {1, 0}}, {and_helper, {0, 1}}, {and_helper, {1, 1}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, ProposesEveryWiringOfNoRowsOnThePerWiringPath) {
    // No rows leave nothing for a wiring to get wrong.
    vocabulary = {and_helper, identity_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings, 0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, {}).size(), 6u);
    EXPECT_EQ(find_proposed(),
              (std::vector<proposed_call>{{identity_helper, {0}}, {identity_helper, {1}}, {and_helper, {0, 0}},
                                          {and_helper, {1, 0}}, {and_helper, {0, 1}}, {and_helper, {1, 1}}}));
}

// Tables are made only when smaller than the rows the helper would otherwise be called on.

TEST_F(BooleanTabledHelperSynthesizerTest, AHelperIsNotTabledWhenItsTableHasMoreSettingsThanItsCallsHaveRows) {
    // One input, so `and` has one wiring, (0, 0); three rows are fewer than its four settings.
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {true}, .output = true},
                                    example{.inputs = {false}, .output = false},
                                    example{.inputs = {true}, .output = true}};
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1}, rows).size(), 1u);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_helper, {0, 0}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, AHelperIsTabledWhenItsTableHasNoMoreSettingsThanItsCallsHaveRows) {
    // One input, one wiring, four rows: as many as `and`'s four settings.
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(k_boolean_default_max_tabled_wirings,
                                                    k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {true}, .output = true},
                                    example{.inputs = {false}, .output = false},
                                    example{.inputs = {true}, .output = true},
                                    example{.inputs = {false}, .output = false}};
    not_evaluated_plainly();
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1}, rows).size(), 1u);
    EXPECT_EQ(find_proposed(), (std::vector<proposed_call>{{and_helper, {0, 0}}}));
}

TEST_F(BooleanTabledHelperSynthesizerTest, TheWiringsLeftUnderTheCapCountTowardsTheRowsATableSaves) {
    // Two inputs give `and` four wirings, but the cap leaves one: three rows are then fewer than four settings.
    vocabulary = {and_helper};
    test_tabled_helper_synthesizer_t sut = make_sut(1, k_boolean_default_max_tabled_params);
    const std::vector<example> rows{example{.inputs = {true, false}, .output = true},
                                    example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, rows).size(), 1u);
}
