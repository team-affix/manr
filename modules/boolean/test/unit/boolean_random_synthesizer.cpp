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

using test_random_synthesizer_t = boolean_random_synthesizer<NiceMock<MockMakeTerm>, NiceMock<MockWriteTerms>,
                                                             NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>>;

// Every term written is appended to `written`, in order; the definition made is `made`.
struct BooleanRandomSynthesizerTest : public ::testing::Test {
    NiceMock<MockMakeTerm> make_term;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_definition = make_primitive(
        "and", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; });
    definition_t not_definition =
        make_primitive("not", 1, [](record&, size_t&, const std::vector<bool>& arguments) { return !arguments[0]; });
    definition_t failing_definition =
        make_primitive("failing", 1, [](record&, size_t&, const std::vector<bool>&) -> bool {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        });

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_primitive("made", 0, [](record&, size_t&, const std::vector<bool>&) { return false; });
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
        return test_random_synthesizer_t(make_term, write_terms, make_definition, make_name, random_terms);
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
    EXPECT_CALL(make_definition, make_definition(std::string("f3"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, and_rows), (std::vector<definition_t>{made}));
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_call_of(written[0], and_definition));
}

TEST_F(BooleanRandomSynthesizerTest, ProposesOnlyTheTermsThatFitEveryRowInTheOrderMade) {
    test_random_synthesizer_t sut = make_sut(4);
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
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(not_x0));
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}

TEST_F(BooleanRandomSynthesizerTest, ProposesATermThatFitsTheOnlyRowsSeen) {
    // x0 is not `and`, but on these two rows it gives the same bits.
    test_random_synthesizer_t sut = make_sut(1);
    ON_CALL(make_term, make_term(_)).WillByDefault(Return(x0));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2},
                             {example{.inputs = {false, true}, .output = false},
                              example{.inputs = {true, true}, .output = true}})
                  .size(),
              1u);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_param(written[0], 0));
}

TEST_F(BooleanRandomSynthesizerTest, SkipsATermWhoseDefinitionFails) {
    test_random_synthesizer_t sut = make_sut(2);
    EXPECT_CALL(make_term, make_term(1u)).WillOnce(Return(failing_x0)).WillOnce(Return(not_x0));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 1},
                             {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = false}})
                  .size(),
              1u);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_TRUE(is_call_of(written[0], not_definition));
}

TEST_F(BooleanRandomSynthesizerTest, MakesNoTermWhenItMayMakeNone) {
    test_random_synthesizer_t sut = make_sut(0);
    EXPECT_CALL(make_term, make_term(_)).Times(0);
    EXPECT_TRUE(sut.synthesize(function_signature{.parameter_count = 2}, and_rows).empty());
}
