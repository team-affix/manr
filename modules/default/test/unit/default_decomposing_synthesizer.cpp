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
#include "synthesizers/default_decomposing_synthesizer.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;
using definition_t = std::shared_ptr<const function_definition>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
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
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>), ());
};

using sut_t = default_decomposing_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockCollectCandidates>,
                                      NiceMock<MockCompareValues>, NiceMock<MockPrintValue>, NiceMock<MockWriteTerm>,
                                      NiceMock<MockMakeDefinition>>;

// Signature int → int over the rows 1 → 10, 2 → 20, 3 → 10, 4 → 20: the outputs are a function of the input's parity.
// Values are ints, printed and compared as such. Terms are named calls; the written one is told by its outer call's
// name and the name of the call inside it. Functions are int → int primitives whose callable is a fixture member.
struct DefaultDecomposingSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type unary_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type to_bool_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &bool_type}};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<example> rows{example{.inputs = {std::any(1)}, .output = std::any(10)},
                              example{.inputs = {std::any(2)}, .output = std::any(20)},
                              example{.inputs = {std::any(3)}, .output = std::any(10)},
                              example{.inputs = {std::any(4)}, .output = std::any(20)}};
    bank_t bank;
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    definition_t made = make_function("composed", nullptr);
    std::vector<std::string> handed;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            const term::call& outer = std::get<term::call>(built.content);
            handed = {outer.definition->name, std::get<term::call>(outer.children.front().content).definition->name};
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    sut_t make_sut(std::vector<definition_t> functions) {
        return sut_t{enumerate_terms, collect_candidates, compare_values, print_value, write_term,
                     make_definition, std::move(functions), 5, 1000, 20, 4};
    }
    static definition_t make_function(std::string name, const type* function_type) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = {}, .expression = nullptr});
    }
    // An int → int primitive giving `values[input]`, failing on an input it has no value for.
    definition_t make_table(std::string name, std::vector<std::pair<int, int>> values) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .function_type = &unary_type,
            .callable = [values](record&, size_t&, const std::any* arguments) -> std::any {
                const int input = std::any_cast<int>(arguments[0]);
                for (const auto& [from, to] : values)
                    if (from == input) return std::any(to);
                throw evaluation_failure{};
            },
            .expression = nullptr});
    }
    default_banked_term make_banked(std::string name, const type* value_type, std::vector<int> values, size_t size) {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(value));
        return default_banked_term{
            .built = term{.content = term::call{.definition = make_function(std::move(name), nullptr), .children = {}}},
            .value_type = value_type,
            .values = std::move(held),
            .size = size};
    }
};

}

TEST_F(DefaultDecomposingSynthesizerTest, NoRowsGiveNothing) {
    sut_t sut = make_sut({});
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, OneOutputGivesNothing) {
    sut_t sut = make_sut({});
    const std::vector<example> same{example{.inputs = {std::any(1)}, .output = std::any(10)},
                                    example{.inputs = {std::any(2)}, .output = std::any(10)}};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, same), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, TheCollectorIsHandedRowsFromEachIntermediateValueToItsOutput) {
    sut_t sut = make_sut({});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 3)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& through, const std::vector<example>& derived) {
            EXPECT_EQ(through.parameter_types, std::vector<const type*>{&int_type});
            EXPECT_EQ(through.return_type, &int_type);
            EXPECT_EQ(derived.size(), 2u);
            EXPECT_EQ(std::any_cast<int>(derived[0].inputs[0]), 1);
            EXPECT_EQ(std::any_cast<int>(derived[0].output), 10);
            EXPECT_EQ(std::any_cast<int>(derived[1].inputs[0]), 0);
            EXPECT_EQ(std::any_cast<int>(derived[1].output), 20);
            return std::vector<definition_t>{};
        });
    sut.synthesize(signature, rows);
}

TEST_F(DefaultDecomposingSynthesizerTest, ACollectedCandidateIsWrittenAroundTheIntermediate) {
    sut_t sut = make_sut({});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 3)};
    const definition_t outer = make_function("outer", &unary_type);
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(std::vector<definition_t>{outer}));
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("composed", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, (std::vector<std::string>{"outer", "parity"}));
}

TEST_F(DefaultDecomposingSynthesizerTest, AnIntermediateOnWhichTwoOutputsMeetIsSkipped) {
    sut_t sut = make_sut({});
    bank = {make_banked("half", &int_type, {0, 1, 1, 2}, 3)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, AnIntermediateOfOneNodeIsSkipped) {
    sut_t sut = make_sut({});
    bank = {make_banked("x0", &int_type, {1, 2, 3, 4}, 1)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, AFunctionTypedIntermediateIsSkipped) {
    sut_t sut = make_sut({});
    bank = {make_banked("increment", &unary_type, {1, 0, 1, 0}, 3)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, AnIntermediateLargerThanTheMostIsNotTried) {
    sut_t sut = make_sut({});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 6)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, AGivenFunctionThatGivesTheOutputsFromTheIntermediateIsApplied) {
    sut_t sut = make_sut({make_table("wrong", {{0, 20}, {1, 20}}), make_table("scale", {{0, 20}, {1, 10}})});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 3)};
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, (std::vector<std::string>{"scale", "parity"}));
}

TEST_F(DefaultDecomposingSynthesizerTest, AFunctionThatFailsOnAnIntermediateValueIsSkipped) {
    sut_t sut = make_sut({make_table("partial", {{1, 10}})});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 3)};
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, AFunctionOfAnotherParameterTypeIsNotApplied) {
    const definition_t other = make_function("other", &to_bool_type);
    sut_t sut = make_sut({other});
    bank = {make_banked("flag", &bool_type, {1, 0, 1, 0}, 3)};
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(DefaultDecomposingSynthesizerTest, TwoFunctionsAreChainedWhenTheFirstStillDecidesTheOutputs) {
    sut_t sut = make_sut({make_table("negate", {{0, 0}, {1, -1}}), make_table("scale", {{0, 20}, {-1, 10}})});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 3)};
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed.front(), "scale");
}

TEST_F(DefaultDecomposingSynthesizerTest, TheSmallestDecompositionIsKept) {
    sut_t sut = make_sut({});
    bank = {make_banked("parity", &int_type, {1, 0, 1, 0}, 3), make_banked("modulo", &int_type, {1, 2, 1, 2}, 4)};
    const definition_t first = make_function("first", &unary_type);
    const definition_t second = make_function("second", &unary_type);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce(Return(std::vector<definition_t>{first}))
        .WillOnce(Return(std::vector<definition_t>{second}));
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed, (std::vector<std::string>{"first", "parity"}));
}
