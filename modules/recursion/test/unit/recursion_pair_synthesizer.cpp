#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/recursion_pair_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;
using int_pair = std::pair<int, int>;

struct MockCollectCandidates {
    MOCK_METHOD(std::vector<definition_t>, collect_candidates, (const function_signature&, const std::vector<example>&),
                (const));
};
struct MockInlineCall {
    MOCK_METHOD(term, inline_call, (const definition_t&, std::vector<term>), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>), ());
};

// Pairs are std::pair<int, int>; inlining calls the candidate on the argument terms. Rows are a step (n, p) to
// (p.first + p.second, p.first).
struct RecursionPairSynthesizerTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockInlineCall> inline_call;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type part_type{.content = std::type_index(typeid(int))};
    type pair_type{.content = std::type_index(typeid(int_pair))};
    definition_t make_pair = make_primitive("pair", [](const std::any* arguments) {
        return std::any(int_pair{std::any_cast<int>(arguments[0]), std::any_cast<int>(arguments[1])});
    });
    definition_t first = make_primitive("first", [](const std::any* arguments) {
        return std::any(std::any_cast<int_pair>(arguments[0]).first);
    });
    definition_t second = make_primitive("second", [](const std::any* arguments) {
        return std::any(std::any_cast<int_pair>(arguments[0]).second);
    });
    recursion_pair_synthesizer<NiceMock<MockCollectCandidates>, NiceMock<MockInlineCall>, NiceMock<MockWriteTerm>,
                     NiceMock<MockMakeDefinition>>
        sut{collect_candidates, inline_call, write_term, make_definition, &pair_type, &part_type,
            make_pair, first, second};
    function_signature signature{.parameter_types = {&part_type, &pair_type}, .return_type = &pair_type};
    std::vector<example> rows{row(1, {0, 1}, {1, 0}), row(2, {1, 0}, {1, 1}), row(3, {1, 1}, {2, 1})};
    definition_t sum = make_primitive("sum", nullptr);
    definition_t kept = make_primitive("kept", nullptr);
    std::shared_ptr<expression> written = std::make_shared<expression>(
        expression{.parameter_types = {}, .root = 0, .nodes = {}});
    definition_t made = make_primitive("made", nullptr);

    void SetUp() override {
        ON_CALL(inline_call, inline_call(_, _))
            .WillByDefault([](const definition_t& called, std::vector<term> arguments) {
                return term{.content = term::call{.definition = called, .children = std::move(arguments)}};
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault(Return(written));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static example row(int number, int_pair input, int_pair output) {
        return example{.inputs = {std::any(number), std::any(input)}, .output = std::any(output)};
    }
    static definition_t make_primitive(std::string name, std::any (*run)(const std::any*)) {
        function_definition::callable_t callable;
        if (run != nullptr)
            callable = [run](record&, size_t&, const std::any* arguments) { return run(arguments); };
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = std::move(callable),
            .expression = nullptr});
    }
};

}

TEST_F(RecursionPairSynthesizerTest, ASignatureWithNoPairGivesNothing) {
    const function_signature plain{.parameter_types = {&part_type}, .return_type = &part_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(plain, {example{.inputs = {std::any(1)}, .output = std::any(1)}}), nullptr);
}

TEST_F(RecursionPairSynthesizerTest, EachPartIsFittedOnThePairInputsReadAsTheirParts) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& parted, const std::vector<example>& part_rows) {
            EXPECT_EQ(parted.parameter_types, (std::vector<const type*>{&part_type, &part_type, &part_type}));
            EXPECT_EQ(parted.return_type, &part_type);
            EXPECT_EQ(std::any_cast<int>(part_rows[2].inputs[1]), 1);
            EXPECT_EQ(std::any_cast<int>(part_rows[2].output), 2);
            return std::vector<definition_t>{sum};
        })
        .WillOnce([this](const function_signature&, const std::vector<example>& part_rows) {
            EXPECT_EQ(std::any_cast<int>(part_rows[1].output), 1);
            return std::vector<definition_t>{kept};
        });
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _))
        .WillOnce([this](std::vector<const type*>, const term& built) {
            const term::call& paired = std::get<term::call>(built.content);
            EXPECT_EQ(paired.definition, make_pair);
            const term::call& summed = std::get<term::call>(paired.children[0].content);
            EXPECT_EQ(summed.definition, sum);
            EXPECT_EQ(std::get<term::param>(summed.children[0].content).index, 0u);
            EXPECT_EQ(std::get<term::call>(summed.children[1].content).definition, first);
            EXPECT_EQ(std::get<term::call>(summed.children[2].content).definition, second);
            EXPECT_EQ(std::get<term::call>(paired.children[1].content).definition, kept);
            return written;
        });
    EXPECT_CALL(make_definition, make_definition("paired", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(RecursionPairSynthesizerTest, APartWithNoCandidateGivesNothing) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce(Return(std::vector<definition_t>{sum}))
        .WillOnce(Return(std::vector<definition_t>{}));
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionPairSynthesizerTest, AnOutputThatIsNoPairIsFittedWholeOnThePairsParts) {
    const function_signature to_part{.parameter_types = {&pair_type}, .return_type = &part_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& parted, const std::vector<example>& part_rows) {
            EXPECT_EQ(parted.parameter_types, (std::vector<const type*>{&part_type, &part_type}));
            EXPECT_EQ(std::any_cast<int>(part_rows[0].output), 7);
            return std::vector<definition_t>{sum};
        });
    EXPECT_CALL(make_definition, make_definition("parted", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(to_part, {example{.inputs = {std::any(int_pair{3, 4})}, .output = std::any(7)}}), made);
}
