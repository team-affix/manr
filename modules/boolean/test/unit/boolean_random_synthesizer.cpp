#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "synthesizers/boolean_random_synthesizer.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;

struct MockMakeTerm {
    MOCK_METHOD(term, make_term, (size_t));
};

struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&));
};

struct MockEvaluatePlainly {
    MOCK_METHOD(std::vector<bool>, evaluate, (const expression&, const std::vector<bool>&), (const));
};

struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>));
};

struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using test_random_synthesizer_t =
    boolean_random_synthesizer<NiceMock<MockMakeTerm>, NiceMock<MockWriteTerms>, NiceMock<MockEvaluatePlainly>,
                               NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// Every term written gets an expression of its own, and both are appended, in order, to `written`. By default the
// plain evaluator evaluates the term written as the expression it is given on the one row of its arguments, and a
// definition made appends the term written as its expression to `proposed`.
struct BooleanRandomSynthesizerTest : public ::testing::Test {
    NiceMock<MockMakeTerm> make_term;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockEvaluatePlainly> evaluate_plainly;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_definition = make_primitive("and", 2, &and_rows_of);
    definition_t not_definition = make_primitive("not", 1, &not_rows_of);
    definition_t failing_definition = make_primitive("failing", 1, &failing_rows_of);

    definition_t made = make_primitive("made", 0, &not_rows_of);
    std::vector<std::pair<term, std::shared_ptr<expression>>> written;
    std::vector<term> proposed;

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
            .WillByDefault([this](size_t parameter_count, const std::vector<term>& terms) {
                std::shared_ptr<expression> e = std::make_shared<expression>(
                    expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
                written.emplace_back(terms.front(), e);
                return e;
            });
        ON_CALL(evaluate_plainly, evaluate(_, _))
            .WillByDefault([this](const expression& e, const std::vector<bool>& arguments) {
                for (const std::pair<term, std::shared_ptr<expression>>& entry : written)
                    if (entry.second.get() == &e) return std::vector<bool>{evaluate_term(entry.first, arguments)};
                throw std::logic_error("no term was written as this expression");
            });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([this](std::string, std::shared_ptr<expression> e) {
                for (const std::pair<term, std::shared_ptr<expression>>& entry : written)
                    if (entry.second == e) proposed.push_back(entry.first);
                return made;
            });
    }

    test_random_synthesizer_t make_sut(size_t random_terms) {
        return test_random_synthesizer_t(make_term, write_terms, evaluate_plainly, make_definition, make_name,
                                         random_terms);
    }

    // The bit a term gives on one row of arguments. Recursive.
    static bool evaluate_term(const term& evaluated, const std::vector<bool>& arguments) {
        const term::param* const param = std::get_if<term::param>(&evaluated.content);
        if (param != nullptr) return arguments[param->index];
        const term::call& call = std::get<term::call>(evaluated.content);
        columns row{.row_count = 1, .bits = {}};
        for (const term& child : call.children)
            row.bits.push_back(bit_column::pack({evaluate_term(child, arguments)}));
        record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = std::numeric_limits<size_t>::max();
        return bit_at(call.definition->callable(scratch, remaining_steps, row), 0);
    }

    // The bit one row of a column holds.
    static bool bit_at(const bit_column& column, size_t row) {
        return bit_reader{}.read_bit(column, row);
    }

    static bit_column and_rows_of(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = bit_at(arguments.bits[0], row) && bit_at(arguments.bits[1], row);
        return bit_column::pack(given);
    }

    static bit_column not_rows_of(record&, size_t&, const columns& arguments) {
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = arguments.bits.empty() || !bit_at(arguments.bits[0], row);
        return bit_column::pack(given);
    }

    static bit_column failing_rows_of(record&, size_t&, const columns&) {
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
    EXPECT_CALL(make_term, make_term(2u)).Times(3).WillRepeatedly(Return(not_x0));
    sut.synthesize(function_signature{.parameter_count = 2}, and_rows);
}

TEST_F(BooleanRandomSynthesizerTest, ReturnsTheDefinitionMadeFromTheNewNameAndTheWrittenTerm) {
    test_random_synthesizer_t sut = make_sut(1);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(and_x0_x1));
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(1);
    EXPECT_CALL(make_definition, make_definition(std::string("f3"), _));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows), (std::vector<definition_t>{made}));
    ASSERT_EQ(proposed.size(), 1u);
    EXPECT_TRUE(is_call_of(proposed[0], and_definition));
}

TEST_F(BooleanRandomSynthesizerTest, WritesEveryTermItTriesAndMakesADefinitionOnlyOfOneThatFits) {
    test_random_synthesizer_t sut = make_sut(2);
    EXPECT_CALL(make_term, make_term(2u)).WillOnce(Return(not_x0)).WillOnce(Return(and_x0_x1));
    EXPECT_CALL(write_terms, write_terms(2u, _)).Times(2);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(1);
    sut.synthesize(function_signature{.parameter_count = 2}, and_rows);
    ASSERT_EQ(written.size(), 2u);
    EXPECT_TRUE(is_call_of(written[0].first, not_definition));
}

TEST_F(BooleanRandomSynthesizerTest, ProposesOnlyTheTermsThatFitEveryRowInTheOrderMade) {
    test_random_synthesizer_t sut = make_sut(4);
    EXPECT_CALL(make_term, make_term(2u))
        .WillOnce(Return(not_x0))
        .WillOnce(Return(and_x1_x0))
        .WillOnce(Return(x0))
        .WillOnce(Return(and_x0_x1));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).size(), 2u);
    ASSERT_EQ(proposed.size(), 2u);
    const term::call& first = std::get<term::call>(proposed[0].content);
    EXPECT_EQ(first.definition, and_definition);
    EXPECT_TRUE(is_param(first.children[0], 1));
    const term::call& second = std::get<term::call>(proposed[1].content);
    EXPECT_EQ(second.definition, and_definition);
    EXPECT_TRUE(is_param(second.children[0], 0));
}

TEST_F(BooleanRandomSynthesizerTest, ProposesNothingWhenNoTermFits) {
    test_random_synthesizer_t sut = make_sut(2);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(not_x0));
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
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(x0));
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, rows).empty());
}

TEST_F(BooleanRandomSynthesizerTest, EvaluatesTheWrittenTermPlainlyOnEachRowsInputsInOrder) {
    test_random_synthesizer_t sut = make_sut(1);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(and_x0_x1));
    {
        InSequence order;
        for (const example& row : and_rows)
            EXPECT_CALL(evaluate_plainly, evaluate(_, row.inputs));
    }
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).size(), 1u);
}

TEST_F(BooleanRandomSynthesizerTest, StopsAtTheFirstRowATermGetsWrong) {
    // not(x0) gives true on the first row of `and`, which gives false.
    test_random_synthesizer_t sut = make_sut(1);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(not_x0));
    EXPECT_CALL(evaluate_plainly, evaluate(_, _)).Times(1);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}

TEST_F(BooleanRandomSynthesizerTest, ProposesNoTermThatGivesOtherThanOneBit) {
    test_random_synthesizer_t sut = make_sut(2);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(and_x0_x1));
    EXPECT_CALL(evaluate_plainly, evaluate(_, _))
        .WillOnce(Return(std::vector<bool>{}))
        .WillOnce(Return(std::vector<bool>{false, false}));
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}

TEST_F(BooleanRandomSynthesizerTest, ProposesATermThatFitsTheOnlyRowsSeen) {
    // x0 is not `and`, but on these two rows it gives the same bits.
    test_random_synthesizer_t sut = make_sut(1);
    const std::vector<example> rows{example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {true, true}, .output = true}};
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(x0));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, rows).size(), 1u);
    ASSERT_EQ(proposed.size(), 1u);
    EXPECT_TRUE(is_param(proposed[0], 0));
}

TEST_F(BooleanRandomSynthesizerTest, SkipsATermWhoseDefinitionFails) {
    test_random_synthesizer_t sut = make_sut(2);
    const std::vector<example> rows{example{.inputs = {false}, .output = true},
                                    example{.inputs = {true}, .output = false}};
    EXPECT_CALL(make_term, make_term(1u)).WillOnce(Return(failing_x0)).WillOnce(Return(not_x0));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1}, rows).size(), 1u);
    ASSERT_EQ(proposed.size(), 1u);
    EXPECT_TRUE(is_call_of(proposed[0], not_definition));
}

TEST_F(BooleanRandomSynthesizerTest, MakesNoTermWhenItMayMakeNone) {
    test_random_synthesizer_t sut = make_sut(0);
    EXPECT_CALL(make_term, make_term(_)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}
