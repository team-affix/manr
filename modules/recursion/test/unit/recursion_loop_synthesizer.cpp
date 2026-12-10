#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/recursion_loop_synthesizer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;
using bank_t = std::vector<default_banked_term>;

struct MockEnumerateTerms {
    MOCK_METHOD(std::shared_ptr<const bank_t>, enumerate_terms,
                (const std::vector<const type*>&, const std::vector<std::vector<std::any>>&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(std::vector<definition_t>, collect_candidates, (const function_signature&, const std::vector<example>&),
                (const));
};
struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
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

using sut_t = recursion_loop_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockCollectCandidates>,
                               NiceMock<MockCompareValues>, NiceMock<MockPrintValue>, NiceMock<MockInlineCall>,
                               NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;

// Parts are ints. The enumerated parts of a step are x0, x1 and mod(x0, x1); a written part runs the term it was
// written from. The rows are greatest common divisors.
struct RecursionLoopSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockInlineCall> inline_call;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type part_type{.content = std::type_index(typeid(int))};
    type pair_type{.content = std::type_index(typeid(std::pair<int, int>))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    definition_t make_pair = make_named("pair");
    definition_t first = make_named("first");
    definition_t second = make_named("second");
    definition_t until = make_named("until");
    definition_t modulo = make_running("mod", [](const std::any* arguments) {
        const int divisor = std::any_cast<int>(arguments[1]);
        if (divisor == 0) throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        return std::any(std::any_cast<int>(arguments[0]) % divisor);
    });
    definition_t second_is_zero = make_running("second_is_zero", [](const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[1]) == 0);
    });
    sut_t sut{enumerate_terms, collect_candidates, compare_values, print_value, inline_call, write_term,
              make_definition, &part_type, &pair_type, &boolean_type, make_pair, first, second, until, 16, 1000};
    function_signature signature{.parameter_types = {&part_type, &part_type}, .return_type = &part_type};
    std::vector<example> rows{row(6, 4, 2), row(9, 6, 3), row(5, 3, 1), row(8, 8, 8)};
    std::vector<std::pair<std::string, term>> written;
    std::vector<definition_t> made;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault(Return(std::make_shared<const bank_t>(bank_t{
                banked(param(0)), banked(param(1)),
                banked(term{.content = term::call{.definition = modulo, .children = {param(0), param(1)}}})})));
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(inline_call, inline_call(_, _))
            .WillByDefault([](const definition_t& called, std::vector<term> arguments) {
                return term{.content = term::call{.definition = called, .children = std::move(arguments)}};
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            written.emplace_back("", built);
            return std::make_shared<expression>(expression{.parameter_types = {}, .root = written.size() - 1,
                                                           .nodes = {}});
        });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([this](std::string name, std::shared_ptr<expression> body) {
                const term built = written[body->root].second;
                made.push_back(std::make_shared<const function_definition>(function_definition{
                    .name = name,
                    .function_type = nullptr,
                    .callable = [built](record&, size_t&, const std::any* arguments) {
                        return run(built, arguments);
                    },
                    .expression = body}));
                return made.back();
            });
        ON_CALL(collect_candidates, collect_candidates(_, _))
            .WillByDefault(Return(std::vector<definition_t>{second_is_zero}));
    }
    static example row(int left, int right, int output) {
        return example{.inputs = {std::any(left), std::any(right)}, .output = std::any(output)};
    }
    static term param(size_t index) { return term{.content = term::param{.index = index}}; }
    default_banked_term banked(term built) {
        return default_banked_term{.built = std::move(built), .value_type = &part_type, .values = {}, .size = 1};
    }
    static std::any run(const term& built, const std::any* arguments) {
        if (const term::param* read = std::get_if<term::param>(&built.content)) return arguments[read->index];
        const term::call& call = std::get<term::call>(built.content);
        std::vector<std::any> values;
        for (const term& child : call.children)
            values.push_back(run(child, arguments));
        record scratch{.output = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = 10;
        return call.definition->callable(scratch, remaining_steps, values.data());
    }
    static definition_t make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static definition_t make_running(std::string name, std::any (*running)(const std::any*)) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .function_type = nullptr,
            .callable = [running](record&, size_t&, const std::any* arguments) { return running(arguments); },
            .expression = nullptr});
    }
};

}

TEST_F(RecursionLoopSynthesizerTest, AFunctionOfAnythingButTwoPartsGivesNothing) {
    const function_signature of_one{.parameter_types = {&part_type}, .return_type = &part_type};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(of_one, rows), nullptr);
}

TEST_F(RecursionLoopSynthesizerTest, TheTestIsHandedTheStatesBeforeTheLastWhosePartIsTheOutputAsFalseAndItAsTrue) {
    ON_CALL(enumerate_terms, enumerate_terms(_, _))
        .WillByDefault(Return(std::make_shared<const bank_t>(bank_t{
            banked(param(1)),
            banked(term{.content = term::call{.definition = modulo, .children = {param(0), param(1)}}})})));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& test_signature, const std::vector<example>& tests) {
            EXPECT_EQ(test_signature.parameter_types, (std::vector<const type*>{&part_type, &part_type}));
            EXPECT_EQ(test_signature.return_type, &boolean_type);
            std::vector<std::string> read;
            for (const example& test : tests)
                read.push_back(std::to_string(std::any_cast<int>(test.inputs[0])) + "," +
                               std::to_string(std::any_cast<int>(test.inputs[1])) + "=" +
                               (std::any_cast<bool>(test.output) ? "t" : "f"));
            EXPECT_THAT(read, ::testing::UnorderedElementsAre("6,4=f", "4,2=f", "2,0=t", "9,6=f", "6,3=f", "3,0=t",
                                                              "5,3=f", "3,2=f", "2,1=f", "1,0=t", "8,8=f",
                                                              "8,0=t"));
            return std::vector<definition_t>{second_is_zero};
        });
    EXPECT_NE(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionLoopSynthesizerTest, ALoopThatRunsEveryRowIsWrittenAsAPartOfTheStateTheTestStopsAt) {
    const definition_t found = sut.synthesize(signature, rows);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->name, "looped");
    const term::call& out = std::get<term::call>(written.back().second.content);
    EXPECT_EQ(out.definition, first);
    const term::call& looped = std::get<term::call>(out.children[0].content);
    EXPECT_EQ(looped.definition, until);
    EXPECT_EQ(std::get<term::reference>(looped.children[0].content).definition->name, "done");
    EXPECT_EQ(std::get<term::reference>(looped.children[1].content).definition->name, "step");
    const term::call& started = std::get<term::call>(looped.children[2].content);
    EXPECT_EQ(started.definition, make_pair);
    EXPECT_EQ(std::get<term::param>(started.children[1].content).index, 1u);
}

TEST_F(RecursionLoopSynthesizerTest, TheStepIsThePairOfItsPartsOnTheStatesFirstAndSecond) {
    sut.synthesize(signature, rows);
    const term::call& step = std::get<term::call>(written[written.size() - 2].second.content);
    EXPECT_EQ(step.definition, make_pair);
    const term::call& kept = std::get<term::call>(step.children[0].content);
    EXPECT_EQ(std::get<term::call>(kept.children[0].content).definition, first);
    EXPECT_EQ(std::get<term::call>(kept.children[1].content).definition, second);
}

TEST_F(RecursionLoopSynthesizerTest, ATestThatMissesARowWhenRunIsSkipped) {
    const definition_t never = make_running("never", [](const std::any*) { return std::any(true); });
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(std::vector<definition_t>{never}));
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionLoopSynthesizerTest, AStepWhoseOrbitNeverReachesTheOutputGivesTheTestNoRows) {
    ON_CALL(enumerate_terms, enumerate_terms(_, _))
        .WillByDefault(Return(std::make_shared<const bank_t>(bank_t{banked(param(0)), banked(param(1))})));
    rows.push_back(row(7, 2, 1));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
