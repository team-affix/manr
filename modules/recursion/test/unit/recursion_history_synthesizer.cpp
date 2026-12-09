#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/recursion_history_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/recursion_value_split.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;
using int_pair = std::pair<int, int>;

struct MockSynthesizeFolded {
    MOCK_METHOD(definition_t, synthesize, (const function_signature&, const std::vector<example>&), (const));
};
struct MockSplitValue {
    MOCK_METHOD(std::optional<recursion_value_split>, split_value, (const std::any&), (const));
};
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&), (const));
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

using sut_t = recursion_history_synthesizer<NiceMock<MockSynthesizeFolded>, NiceMock<MockSplitValue>,
                                            NiceMock<MockPrintValue>,
                                  NiceMock<MockCountSize>, NiceMock<MockInlineCall>, NiceMock<MockWriteTerm>,
                                  NiceMock<MockMakeDefinition>>;

// Counts are ints; a positive count splits into itself and the count one less. Rows are Fibonacci numbers on 0 … 4.
// Every written model is a new expression; the size of a model is set by `sizes`, in the order models are made.
struct RecursionHistorySynthesizerTest : public ::testing::Test {
    NiceMock<MockSynthesizeFolded> synthesize_folded;
    NiceMock<MockSplitValue> split_value;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockCountSize> count_size;
    NiceMock<MockInlineCall> inline_call;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type count_type{.content = std::type_index(typeid(int))};
    type pair_type{.content = std::type_index(typeid(int_pair))};
    definition_t make_pair = std::make_shared<const function_definition>(function_definition{
        .name = "pair",
        .function_type = nullptr,
        .callable = [](record&, size_t&, const std::any* arguments) -> std::any {
            return std::any(int_pair{std::any_cast<int>(arguments[0]), std::any_cast<int>(arguments[1])});
        },
        .expression = nullptr});
    definition_t first = make_named("first");
    sut_t sut{synthesize_folded, split_value, print_value, count_size, inline_call, write_term, make_definition,
              &count_type, &count_type, &pair_type, make_pair, first};
    function_signature signature{.parameter_types = {&count_type}, .return_type = &count_type};
    std::vector<example> rows{row(0, 0), row(1, 1), row(2, 1), row(3, 2), row(4, 3)};
    definition_t folded = make_named("folded");
    std::vector<definition_t> made;

    void SetUp() override {
        ON_CALL(split_value, split_value(_))
            .WillByDefault([](const std::any& split) -> std::optional<recursion_value_split> {
            const int count = std::any_cast<int>(split);
            if (count <= 0) return std::nullopt;
            return recursion_value_split{.fields = {std::any(count)}, .children = {std::any(count - 1)}};
        });
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(inline_call, inline_call(_, _))
            .WillByDefault([](const definition_t& called, std::vector<term> arguments) {
                return term{.content = term::call{.definition = called, .children = std::move(arguments)}};
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([](std::vector<const type*>, const term&) {
            return std::make_shared<expression>(expression{.parameter_types = {}, .root = 0, .nodes = {}});
        });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([this](std::string name, std::shared_ptr<expression> body) {
                made.push_back(std::make_shared<const function_definition>(function_definition{
                    .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = body}));
                return made.back();
            });
        ON_CALL(count_size, count_size(_)).WillByDefault(Return(10));
    }
    static example row(int count, int output) {
        return example{.inputs = {std::any(count)}, .output = std::any(output)};
    }
    static definition_t make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(RecursionHistorySynthesizerTest, AnOutputOfAnotherTypeThanThePartsGivesNothing) {
    const function_signature to_pair{.parameter_types = {&count_type}, .return_type = &pair_type};
    EXPECT_CALL(synthesize_folded, synthesize(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(to_pair, rows), nullptr);
}

TEST_F(RecursionHistorySynthesizerTest, TheFoldOfPairsIsHandedEachRowWithTheOutputOfItsChildAndTheBaseWithTheUnknown) {
    EXPECT_CALL(synthesize_folded, synthesize(_, _))
        .WillRepeatedly([this](const function_signature& widened, const std::vector<example>& widened_rows) {
            EXPECT_EQ(widened.parameter_types, signature.parameter_types);
            EXPECT_EQ(widened.return_type, &pair_type);
            EXPECT_EQ(widened_rows.size(), 5u);
            EXPECT_EQ(std::any_cast<int_pair>(widened_rows[4].output), (int_pair{3, 2}));
            EXPECT_EQ(std::any_cast<int_pair>(widened_rows[1].output), (int_pair{1, 0}));
            return nullptr;
        });
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionHistorySynthesizerTest, EveryOutputSeenIsTriedAsTheOutputBeforeTheFirst) {
    std::vector<int> unknowns;
    EXPECT_CALL(synthesize_folded, synthesize(_, _))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& widened_rows) {
            unknowns.push_back(std::any_cast<int_pair>(widened_rows[0].output).second);
            return nullptr;
        });
    sut.synthesize(signature, rows);
    EXPECT_EQ(unknowns, (std::vector<int>{0, 1, 2, 3}));
}

TEST_F(RecursionHistorySynthesizerTest, NoMoreThanTheMostUnknownsAreTriedTheFirstSeenFirst) {
    sut_t capped{synthesize_folded, split_value, print_value, count_size, inline_call, write_term, make_definition,
                 &count_type, &count_type, &pair_type, make_pair, first, 2};
    rows = {row(0, 5), row(1, 3), row(2, 8), row(3, 3)};
    std::vector<int> unknowns;
    EXPECT_CALL(synthesize_folded, synthesize(_, _))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& widened_rows) {
            unknowns.push_back(std::any_cast<int_pair>(widened_rows[0].output).second);
            return nullptr;
        });
    capped.synthesize(signature, rows);
    EXPECT_EQ(unknowns, (std::vector<int>{5, 3}));
}

TEST_F(RecursionHistorySynthesizerTest, ARowWhoseChildIsNoRowIsLeftOut) {
    rows = {row(0, 0), row(1, 1), row(3, 2)};
    EXPECT_CALL(synthesize_folded, synthesize(_, _))
        .WillRepeatedly([](const function_signature&, const std::vector<example>& widened_rows) {
            EXPECT_EQ(widened_rows.size(), 2u);
            return nullptr;
        });
    sut.synthesize(signature, rows);
}

TEST_F(RecursionHistorySynthesizerTest, TheSmallestModelIsTheFirstPartOfTheFoldOfPairs) {
    EXPECT_CALL(synthesize_folded, synthesize(_, _)).WillRepeatedly(Return(folded));
    EXPECT_CALL(count_size, count_size(_)).WillOnce(Return(12)).WillOnce(Return(9)).WillRepeatedly(Return(11));
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _))
        .Times(4)
        .WillRepeatedly([this](std::vector<const type*>, const term& built) {
            const term::call& remembered = std::get<term::call>(built.content);
            EXPECT_EQ(remembered.definition, first);
            const term::call& inner = std::get<term::call>(remembered.children[0].content);
            EXPECT_EQ(inner.definition, folded);
            EXPECT_EQ(std::get<term::param>(inner.children[0].content).index, 0u);
            return std::make_shared<expression>(expression{.parameter_types = {}, .root = 0, .nodes = {}});
        });
    const definition_t found = sut.synthesize(signature, rows);
    ASSERT_EQ(made.size(), 4u);
    EXPECT_EQ(found, made[1]);
    EXPECT_EQ(found->name, "remembered");
}

TEST_F(RecursionHistorySynthesizerTest, AValueSplittingIntoTwoChildrenGivesNothing) {
    ON_CALL(split_value, split_value(_))
        .WillByDefault([](const std::any& split) -> std::optional<recursion_value_split> {
        if (std::any_cast<int>(split) <= 0) return std::nullopt;
        return recursion_value_split{.fields = {}, .children = {std::any(0), std::any(0)}};
    });
    EXPECT_CALL(synthesize_folded, synthesize(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
