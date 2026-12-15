#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/boolean_enumerating_synthesizer.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::DoAll;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;
using ::testing::SaveArg;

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

// The vocabulary handed out is `vocabulary`; the terms written are captured in `written`; `not` counts its calls.
struct BooleanEnumeratingSynthesizerTest : public ::testing::Test {
    NiceMock<MockGetDefinitions> get_definitions;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    size_t not_calls = 0;
    definition_t and_definition = make_primitive(
        "and", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; });
    definition_t or_definition = make_primitive(
        "or", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] || arguments[1]; });
    definition_t not_definition =
        make_primitive("not", 1, [this](record&, size_t&, const std::vector<bool>& arguments) {
            ++not_calls;
            return !arguments[0];
        });
    definition_t true_definition =
        make_primitive("true", 0, [](record&, size_t&, const std::vector<bool>&) { return true; });
    definition_t false_definition =
        make_primitive("false", 0, [](record&, size_t&, const std::vector<bool>&) { return false; });
    std::vector<definition_t> vocabulary{and_definition, or_definition, not_definition, true_definition,
                                         false_definition};

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made = make_primitive("made", 0, [](record&, size_t&, const std::vector<bool>&) { return false; });
    std::vector<term> written;

    std::vector<example> nand_rows{example{.inputs = {false, false}, .output = true},
                                   example{.inputs = {false, true}, .output = true},
                                   example{.inputs = {true, false}, .output = true},
                                   example{.inputs = {true, true}, .output = false}};

    void SetUp() override {
        ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(vocabulary));
        ON_CALL(make_name, make_name()).WillByDefault(Return("f1"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault(DoAll(SaveArg<1>(&written), Return(expression_written)));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }

    test_enumerating_synthesizer_t make_sut(size_t max_candidates, size_t max_size) {
        return test_enumerating_synthesizer_t(get_definitions, write_terms, make_definition, make_name,
                                              max_candidates, max_size);
    }

    static definition_t make_primitive(const char* name, size_t parameter_count,
                                       function_definition::callable_t callable) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = callable, .expression = nullptr});
    }

    static bool evaluate(const term& evaluated, const std::vector<bool>& inputs) {
        if (const term::param* param = std::get_if<term::param>(&evaluated.content)) return inputs[param->index];
        const term::call& call = std::get<term::call>(evaluated.content);
        std::vector<bool> arguments;
        for (const term& child : call.children)
            arguments.push_back(evaluate(child, inputs));
        record scratch{.output = false, .steps = 0, .evaluations = {}};
        size_t remaining_steps = 1000;
        return call.definition->callable(scratch, remaining_steps, arguments);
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
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    EXPECT_CALL(write_terms, write_terms(2u, _)).WillOnce(DoAll(SaveArg<1>(&written), Return(expression_written)));
    EXPECT_CALL(make_definition, make_definition(std::string("f1"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows), made);
    EXPECT_EQ(written.size(), 1u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAnInputWhenTheRowsCopyIt) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {false, true}, .output = true},
                    example{.inputs = {true, false}, .output = false}});
    ASSERT_EQ(written.size(), 1u);
    const term::param* param = std::get_if<term::param>(&written[0].content);
    ASSERT_NE(param, nullptr);
    EXPECT_EQ(param->index, 1u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAnInputBeforeALargerTreeThatAlsoFits) {
    // `and(x0, true)` and `or(x0, false)` fit as well, but the size-1 param comes first.
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {true, false}, .output = true},
                    example{.inputs = {false, true}, .output = false}});
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(count_nodes(written[0]), 1u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesAConstantWhenEveryRowGivesIt) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = true}});
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = std::get_if<term::call>(&written[0].content);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, true_definition);
    EXPECT_TRUE(call->children.empty());
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesTheSmallestFittingTree) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    sut.synthesize(function_signature{.parameter_count = 2}, nand_rows);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(count_nodes(written[0]), 4u);
    for (const example& row : nand_rows)
        EXPECT_EQ(evaluate(written[0], row.inputs), row.output);
}

TEST_F(BooleanEnumeratingSynthesizerTest, DropsTreesWhoseOutputsRepeatAnEarlierTree) {
    // With only `not`, `not(x0)` is new and `not(not(x0))` repeats `x0`, so nothing larger is ever built: `not` runs
    // twice per row on the two rows, and nothing fits.
    vocabulary = {not_definition};
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    const definition_t synthesized = sut.synthesize(
        function_signature{.parameter_count = 1},
        {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = true}});
    EXPECT_EQ(synthesized, nullptr);
    EXPECT_EQ(not_calls, 4u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesNothingOnceItHasTriedAsManyTreesAsItMay) {
    vocabulary = {and_definition, not_definition};
    test_enumerating_synthesizer_t sut = make_sut(4, k_boolean_default_max_size);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows), nullptr);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesNothingWhenTheFittingTreeIsLargerThanItMayBuild) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, 3);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows), nullptr);
}

TEST_F(BooleanEnumeratingSynthesizerTest, ProposesATreeOfExactlyTheLargestSize) {
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, 4);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, nand_rows), made);
    ASSERT_EQ(written.size(), 1u);
    EXPECT_EQ(count_nodes(written[0]), 4u);
}

TEST_F(BooleanEnumeratingSynthesizerTest, SkipsACallWhoseDefinitionFails) {
    const definition_t failing = make_primitive("failing", 1, [](record&, size_t&, const std::vector<bool>&) -> bool {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
    });
    vocabulary = {failing, not_definition};
    test_enumerating_synthesizer_t sut = make_sut(k_boolean_default_max_candidates, k_boolean_default_max_size);
    sut.synthesize(function_signature{.parameter_count = 1},
                   {example{.inputs = {false}, .output = true}, example{.inputs = {true}, .output = false}});
    ASSERT_EQ(written.size(), 1u);
    const term::call* call = std::get_if<term::call>(&written[0].content);
    ASSERT_NE(call, nullptr);
    EXPECT_EQ(call->definition, not_definition);
}
