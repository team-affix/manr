#include <cstddef>
#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/boolean_helper_synthesizer.hpp"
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

using test_helper_synthesizer_t =
    boolean_helper_synthesizer<NiceMock<MockGetDefinitions>, NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>,
                               NiceMock<MockMakeName>>;

// Helpers have an expression; primitives do not. The terms written are captured in `written`.
struct BooleanHelperSynthesizerTest : public ::testing::Test {
    NiceMock<MockGetDefinitions> get_definitions;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;

    definition_t and_primitive = make_definition_of(
        "and", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; },
        false);
    definition_t and_helper = make_definition_of(
        "f_and", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; },
        true);
    definition_t xor_helper = make_definition_of(
        "f_xor", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] != arguments[1]; },
        true);
    definition_t identity_helper = make_definition_of(
        "f_id", 1, [](record&, size_t&, const std::vector<bool>& arguments) { return bool(arguments[0]); }, true);
    definition_t other_identity_helper = make_definition_of(
        "f_id2", 1, [](record&, size_t&, const std::vector<bool>& arguments) { return bool(arguments[0]); }, true);
    std::vector<definition_t> vocabulary;

    std::shared_ptr<expression> expression_written =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    definition_t made =
        make_definition_of("made", 0, [](record&, size_t&, const std::vector<bool>&) { return false; }, false);
    std::vector<term> written;

    // x1 alone, on all four rows of two inputs.
    std::vector<example> second_input_rows{example{.inputs = {false, false}, .output = false},
                                           example{.inputs = {false, true}, .output = true},
                                           example{.inputs = {true, false}, .output = false},
                                           example{.inputs = {true, true}, .output = true}};

    void SetUp() override {
        ON_CALL(get_definitions, get_definitions()).WillByDefault(ReturnRef(vocabulary));
        ON_CALL(make_name, make_name()).WillByDefault(Return("f9"));
        ON_CALL(write_terms, write_terms(_, _))
            .WillByDefault(DoAll(SaveArg<1>(&written), Return(expression_written)));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }

    test_helper_synthesizer_t make_sut(size_t max_wirings) {
        return test_helper_synthesizer_t(get_definitions, write_terms, make_definition, make_name, max_wirings);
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

    // The wired inputs of the written call of `expected`, or nothing when the written term is not such a call.
    std::vector<size_t> find_wiring(const definition_t& expected) {
        if (written.size() != 1) return {};
        const term::call* call = std::get_if<term::call>(&written[0].content);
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
    EXPECT_CALL(write_terms, write_terms(2u, _)).WillOnce(DoAll(SaveArg<1>(&written), Return(expression_written)));
    EXPECT_CALL(make_definition, make_definition(std::string("f9"), expression_written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows), made);
    EXPECT_EQ(find_wiring(identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanHelperSynthesizerTest, SkipsPrimitives) {
    vocabulary = {and_primitive};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows), nullptr);
}

TEST_F(BooleanHelperSynthesizerTest, TriesHelpersWithFewerParamsFirst) {
    // `f_and(x1, x1)` fits too, but `f_id` takes fewer params.
    vocabulary = {and_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_wiring(identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanHelperSynthesizerTest, TriesHelpersWithAsManyParamsInVocabularyOrder) {
    vocabulary = {and_primitive, other_identity_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_wiring(other_identity_helper), (std::vector<size_t>{1}));
}

TEST_F(BooleanHelperSynthesizerTest, WiresOneInputToSeveralParams) {
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_wiring(and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesTheFirstFittingWiring) {
    // Wirings count with the first param fastest: (0, 0), (1, 0), (0, 1), ... and xor fits both (1, 0) and (0, 1).
    vocabulary = {xor_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    sut.synthesize(function_signature{.parameter_count = 2},
                   {example{.inputs = {false, false}, .output = false},
                    example{.inputs = {false, true}, .output = true},
                    example{.inputs = {true, false}, .output = true},
                    example{.inputs = {true, true}, .output = false}});
    EXPECT_EQ(find_wiring(xor_helper), (std::vector<size_t>{1, 0}));
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNothingWhenNoWiringFits) {
    vocabulary = {and_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2},
                             {example{.inputs = {false, false}, .output = true},
                              example{.inputs = {true, true}, .output = false}}),
              nullptr);
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNothingOnceItHasTriedAsManyWiringsAsItMay) {
    // `f_and(x1, x1)` is the fourth wiring.
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(3);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows), nullptr);
}

TEST_F(BooleanHelperSynthesizerTest, ProposesAWiringTriedJustWithinTheLimit) {
    vocabulary = {and_helper};
    test_helper_synthesizer_t sut = make_sut(4);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows), made);
    EXPECT_EQ(find_wiring(and_helper), (std::vector<size_t>{1, 1}));
}

TEST_F(BooleanHelperSynthesizerTest, CountsWiringsAcrossHelpers) {
    // `f_id` uses two wirings and fits neither; `f_and(x1, x0)` would be the fourth, the second of `f_and`'s own.
    vocabulary = {and_helper, identity_helper};
    test_helper_synthesizer_t sut = make_sut(3);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 2},
                             {example{.inputs = {false, false}, .output = false},
                              example{.inputs = {false, true}, .output = false},
                              example{.inputs = {true, false}, .output = false},
                              example{.inputs = {true, true}, .output = true}}),
              nullptr);
}

TEST_F(BooleanHelperSynthesizerTest, ProposesNothingWithoutInputs) {
    vocabulary = {identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    EXPECT_EQ(sut.synthesize(function_signature{.parameter_count = 0}, {example{.inputs = {}, .output = true}}),
              nullptr);
}

TEST_F(BooleanHelperSynthesizerTest, SkipsAWiringOnWhichTheHelperFails) {
    const definition_t failing = make_definition_of(
        "f_fail", 1,
        [](record&, size_t&, const std::vector<bool>&) -> bool {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        true);
    vocabulary = {failing, identity_helper};
    test_helper_synthesizer_t sut = make_sut(k_boolean_default_max_wirings);
    sut.synthesize(function_signature{.parameter_count = 2}, second_input_rows);
    EXPECT_EQ(find_wiring(identity_helper), (std::vector<size_t>{1}));
}
