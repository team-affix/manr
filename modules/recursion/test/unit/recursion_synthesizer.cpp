#include <any>
#include <functional>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/recursion_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;

struct MockCollectCandidates {
    MOCK_METHOD(std::vector<definition_t>, collect_candidates, (const function_signature&, const std::vector<example>&),
                (const));
};
struct MockSynthesizeLookup {
    MOCK_METHOD(definition_t, synthesize, (const function_signature&, const std::vector<example>&), (const));
};
struct MockSolveModel {
    MOCK_METHOD(definition_t, solve, (const function_signature&, const std::vector<example>&, size_t), (const));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&), (const));
};
struct MockSplitValue {
    MOCK_METHOD(std::optional<recursion_value_split>, split_value, (const std::any&), (const));
};
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockUnwrapDefinition {
    MOCK_METHOD(definition_t, unwrap_definition, (const definition_t&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(definition_t, make_literal, (const type*, const std::any&), ());
};
struct MockMakePartial {
    MOCK_METHOD(definition_t, make_partial, (const type*, size_t), (const));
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

using sut_t = recursion_synthesizer<NiceMock<MockCollectCandidates>, NiceMock<MockSynthesizeLookup>,
                                    NiceMock<MockSolveModel>, NiceMock<MockCountSize>, NiceMock<MockSplitValue>,
                                    NiceMock<MockPrintValue>, NiceMock<MockCompareValues>,
                                    NiceMock<MockUnwrapDefinition>, NiceMock<MockMakeLiteral>,
                                    NiceMock<MockMakePartial>, NiceMock<MockInlineCall>, NiceMock<MockWriteTerm>,
                                    NiceMock<MockMakeDefinition>>;

// Values are ints, split into their last digit (the field) and the rest (the child); 0 and below do not split. The
// rows are a number's digit sum on 0, 1, 2, 3, 12, 31 and 1213, whose child 121 is no row: its digit 1 and its child
// 12's sum 3 are the inputs 31 gives the step, so 121 takes 31's output. Ints print and compare as such; candidates
// are steps with real callables.
struct RecursionSynthesizerTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockSynthesizeLookup> synthesize_lookup;
    NiceMock<MockSolveModel> solve_model;
    NiceMock<MockCountSize> count_size;
    NiceMock<MockSplitValue> split_value;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockUnwrapDefinition> unwrap_definition;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockMakePartial> make_partial;
    NiceMock<MockInlineCall> inline_call;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type value_type{.content = std::type_index(typeid(int))};
    type other_type{.content = std::type_index(typeid(bool))};
    definition_t fold = make_step("fold", 0);
    std::set<const type*> inferred{&value_type};
    sut_t sut{collect_candidates, synthesize_lookup, solve_model, count_size, split_value,
              print_value, compare_values, unwrap_definition, make_literal, make_partial, inline_call, write_term,
              make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
              std::map<const type*, definition_t>{{&value_type, fold}},
              std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
              inferred, 100, 6, 12, 500};

    function_signature signature{.parameter_types = {&value_type}, .return_type = &value_type};
    std::vector<example> rows{row(0, 0), row(1, 1), row(2, 2), row(3, 3), row(12, 3), row(31, 4), row(1213, 7)};
    definition_t literal = make_step("literal", 0);
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    definition_t made = make_step("folded", 0);
    std::vector<std::string> handed_names;

    void SetUp() override {
        ON_CALL(split_value, split_value(_))
            .WillByDefault([](const std::any& split) -> std::optional<recursion_value_split> {
            const int number = std::any_cast<int>(split);
            if (number <= 0) return std::nullopt;
            return recursion_value_split{.fields = {std::any(number % 10)}, .children = {std::any(number / 10)}};
        });
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(unwrap_definition, unwrap_definition(_)).WillByDefault([](const definition_t& unwrapped) {
            return unwrapped;
        });
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault(Return(literal));
        ON_CALL(inline_call, inline_call(_, _))
            .WillByDefault([](const definition_t& called, std::vector<term> arguments) {
                return term{.content = term::call{.definition = called, .children = std::move(arguments)}};
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            const term::call& call = std::get<term::call>(built.content);
            if (!std::holds_alternative<term::reference>(call.children[0].content)) return written;
            handed_names = {call.definition->name,
                            std::get<term::reference>(call.children[0].content).definition->name,
                            std::get<term::call>(call.children[1].content).definition->name};
            EXPECT_EQ(std::get<term::param>(call.children[2].content).index, 0u);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static example row(int input, int output) {
        return example{.inputs = {std::any(input)}, .output = std::any(output)};
    }
    // A step giving the sum of its arguments and `added`.
    static definition_t make_step(std::string name, int added) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .function_type = nullptr,
            .callable = [added](record&, size_t&, const std::any* arguments) -> std::any {
                return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]) + added);
            },
            .expression = std::make_shared<expression>(::expression{.parameter_types = {}, .root = 0, .nodes = {}})});
    }
    // A step giving what the body gives on its arguments.
    static definition_t make_callable(std::string name, std::function<std::any(const std::any*)> body) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .function_type = nullptr,
            .callable = [body](record&, size_t&, const std::any* arguments) -> std::any { return body(arguments); },
            .expression = std::make_shared<expression>(::expression{.parameter_types = {}, .root = 0, .nodes = {}})});
    }
};

}

TEST_F(RecursionSynthesizerTest, AFunctionOfNoRecursiveValueGivesNothing) {
    const function_signature of_other{.parameter_types = {&other_type}, .return_type = &value_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(of_other, rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, AnOutputTypeWithNoFoldGivesNothing) {
    const function_signature to_other{.parameter_types = {&value_type}, .return_type = &other_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(to_other, rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, RowsWithNoValueThatDoesNotSplitGiveNothing) {
    rows.erase(rows.begin());
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(solve_model, solve(_, _, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, ValuesThatDoNotSplitGivingTwoOutputsGiveNothing) {
    rows.push_back(row(-1, 5));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, TheStepIsHandedTheFieldsThenTheChildrensOutputsOfEveryValueSeen) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& step_signature, const std::vector<example>& step_rows) {
            EXPECT_EQ(step_signature.parameter_types, (std::vector<const type*>{&value_type, &value_type}));
            EXPECT_EQ(step_signature.return_type, &value_type);
            EXPECT_EQ(step_rows.size(), 6u);
            bool seen = false;
            for (const example& step_row : step_rows)
                seen = seen || (std::any_cast<int>(step_row.inputs[0]) == 3 &&
                                std::any_cast<int>(step_row.inputs[1]) == 4 &&
                                std::any_cast<int>(step_row.output) == 7);
            EXPECT_TRUE(seen);
            return std::vector<definition_t>{};
        })
        .WillRepeatedly(Return(std::vector<definition_t>{}));
    sut.synthesize(signature, rows);
}

TEST_F(RecursionSynthesizerTest, AValueWhoseChildIsNoRowAndWasNeverSeenGivesTheStepNoRow) {
    rows = {row(0, 0), row(1, 1), row(45, 9)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([](const function_signature&, const std::vector<example>& step_rows) {
            EXPECT_EQ(step_rows.size(), 1u);
            return std::vector<definition_t>{};
        })
        .WillRepeatedly(Return(std::vector<definition_t>{}));
    sut.synthesize(signature, rows);
}

TEST_F(RecursionSynthesizerTest, AStepThatFoldsEveryRowIsWrittenAsAFoldFromTheOutputOfWhatDoesNotSplit) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_step("sum", 0)}));
    EXPECT_CALL(make_literal, make_literal(&value_type, _)).WillOnce([this](const type*, const std::any& base) {
        EXPECT_EQ(std::any_cast<int>(base), 0);
        return literal;
    });
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("folded", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed_names, (std::vector<std::string>{"fold", "sum", "literal"}));
}

TEST_F(RecursionSynthesizerTest, AStepThatMissesARowWhenFoldedIsSkipped) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_step("plus_one", 1), make_step("sum", 0)}));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed_names[1], "sum");
}

TEST_F(RecursionSynthesizerTest, AStepThatFailsIsSkipped) {
    const definition_t failing = std::make_shared<const function_definition>(function_definition{
        .name = "failing",
        .function_type = nullptr,
        .callable = [](record&, size_t&, const std::any*) -> std::any { throw evaluation_failure{}; },
        .expression = nullptr});
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(std::vector<definition_t>{failing}));
    EXPECT_CALL(make_definition, make_definition(_, _)).WillRepeatedly(Return(failing));
    EXPECT_CALL(make_definition, make_definition("folded", _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, WithNoCandidateTheStepIsTheTableOfItsRows) {
    const definition_t table = make_step("table", 0);
    EXPECT_CALL(synthesize_lookup, synthesize(_, _))
        .WillOnce([this, table](const function_signature& table_signature, const std::vector<example>& table_rows) {
            EXPECT_EQ(table_signature.parameter_types, (std::vector<const type*>{&value_type, &value_type}));
            EXPECT_EQ(table_rows.size(), 6u);
            return table;
        });
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed_names[1], "table");
}

TEST_F(RecursionSynthesizerTest, ANarrowerKeyIsTriedOnTheFewestArgumentsThatGiveOneOutputPerKeyChildrenFirst) {
    rows = {row(0, 0), row(1, 1), row(2, 2), row(12, 2), row(31, 1)};
    const definition_t table = make_step("table", 0);
    const definition_t step = std::make_shared<const function_definition>(function_definition{
        .name = "step",
        .function_type = nullptr,
        .callable = [](record&, size_t&, const std::any* arguments) -> std::any { return arguments[0]; },
        .expression = nullptr});
    EXPECT_CALL(synthesize_lookup, synthesize(_, _))
        .WillOnce(Return(nullptr))
        .WillOnce([this, table](const function_signature& table_signature, const std::vector<example>& table_rows) {
            EXPECT_EQ(table_signature.parameter_types, (std::vector<const type*>{&value_type}));
            EXPECT_EQ(table_rows.size(), 2u);
            return table;
        });
    EXPECT_CALL(write_term, write_term(_, _))
        .WillOnce([this, table](std::vector<const type*> parameter_types, const term& built) {
            EXPECT_EQ(parameter_types.size(), 2u);
            const term::call& call = std::get<term::call>(built.content);
            EXPECT_EQ(call.definition, table);
            EXPECT_EQ(call.children.size(), 1u);
            EXPECT_EQ(std::get<term::param>(call.children[0].content).index, 0u);
            return written;
        })
        .WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("step", written)).WillOnce(Return(step));
    EXPECT_CALL(make_definition, make_definition("folded", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
}

TEST_F(RecursionSynthesizerTest, TheFoldReferencesTheStepUnwrapped) {
    const definition_t sum = make_step("sum", 0);
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(std::vector<definition_t>{sum}));
    EXPECT_CALL(unwrap_definition, unwrap_definition(sum)).WillOnce(Return(make_step("add", 0)));
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed_names[1], "add");
}

TEST_F(RecursionSynthesizerTest, AStepTakingTheContextIsHandedItByPartialApplication) {
    type context_type{.content = std::type_index(typeid(long))};
    const function_signature in_context{.parameter_types = {&context_type, &value_type}, .return_type = &value_type};
    std::vector<example> context_rows;
    for (const long scale : {10L, 20L})
        for (const int number : {0, 1, 2, 12, 31})
            context_rows.push_back(example{.inputs = {std::any(scale), std::any(number)},
                                           .output = std::any(int(scale) * (number % 10 + number / 10))});
    ON_CALL(print_value, print_value(&context_type, _)).WillByDefault([](const type*, const std::any& value) {
        return std::to_string(std::any_cast<long>(value));
    });
    const definition_t step = std::make_shared<const function_definition>(function_definition{
        .name = "step",
        .function_type = &other_type,
        .callable = [](record&, size_t&, const std::any* arguments) -> std::any {
            return std::any(int(std::any_cast<long>(arguments[0])) * std::any_cast<int>(arguments[1]) +
                            std::any_cast<int>(arguments[2]));
        },
        .expression = nullptr});
    const definition_t partial = make_step("partial", 0);
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault([&](const function_signature& fitted, const std::vector<example>&) {
            EXPECT_EQ(fitted.parameter_types, (std::vector<const type*>{&context_type, &value_type, &value_type}));
            return std::vector<definition_t>{step};
        });
    EXPECT_CALL(make_literal, make_literal(&value_type, _)).WillOnce([this](const type*, const std::any& base) {
        EXPECT_EQ(std::any_cast<int>(base), 0);
        return literal;
    });
    EXPECT_CALL(make_partial, make_partial(&other_type, 1)).WillOnce(Return(partial));
    EXPECT_CALL(write_term, write_term(in_context.parameter_types, _))
        .WillOnce([&](std::vector<const type*>, const term& built) {
            const term::call& folded = std::get<term::call>(built.content);
            EXPECT_EQ(folded.definition, fold);
            const term::call& stepped = std::get<term::call>(folded.children[0].content);
            EXPECT_EQ(stepped.definition, partial);
            EXPECT_EQ(std::get<term::reference>(stepped.children[0].content).definition, step);
            EXPECT_EQ(std::get<term::param>(stepped.children[1].content).index, 0u);
            EXPECT_EQ(std::get<term::call>(folded.children[1].content).definition, literal);
            EXPECT_EQ(std::get<term::param>(folded.children[2].content).index, 1u);
            return written;
        });
    EXPECT_EQ(sut.synthesize(in_context, context_rows), made);
}

TEST_F(RecursionSynthesizerTest, BaseRowsGivingTwoOutputsMakeTheBaseAContextArgumentTheyPassThrough) {
    const function_signature in_context{.parameter_types = {&value_type, &value_type}, .return_type = &value_type};
    std::vector<example> context_rows;
    for (const int added : {10, 20})
        for (const int number : {0, 1, 2, 12, 31})
            context_rows.push_back(example{.inputs = {std::any(number), std::any(added)},
                                           .output = std::any(added + number % 10 + number / 10)});
    const definition_t step = std::make_shared<const function_definition>(function_definition{
        .name = "step",
        .function_type = &other_type,
        .callable = [](record&, size_t&, const std::any* arguments) -> std::any {
            return std::any(std::any_cast<int>(arguments[1]) + std::any_cast<int>(arguments[2]));
        },
        .expression = nullptr});
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(std::vector<definition_t>{step}));
    EXPECT_CALL(make_literal, make_literal(_, _)).Times(0);
    EXPECT_CALL(write_term, write_term(in_context.parameter_types, _))
        .WillOnce([&](std::vector<const type*>, const term& built) {
            const term::call& folded = std::get<term::call>(built.content);
            EXPECT_EQ(std::get<term::param>(folded.children[1].content).index, 1u);
            EXPECT_EQ(std::get<term::param>(folded.children[2].content).index, 0u);
            return written;
        });
    EXPECT_EQ(sut.synthesize(in_context, context_rows), made);
}

TEST_F(RecursionSynthesizerTest, WithContextFewerStepRowsThanContextsGiveNoStep) {
    const function_signature in_context{.parameter_types = {&value_type, &value_type}, .return_type = &value_type};
    std::vector<example> context_rows;
    for (const int added : {10, 20, 30, 40})
        context_rows.push_back(example{.inputs = {std::any(0), std::any(added)}, .output = std::any(added)});
    context_rows.push_back(example{.inputs = {std::any(1), std::any(10)}, .output = std::any(11)});
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(in_context, context_rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, WhenNoStepIsReadTheStepIsSolvedOnTheRowsOfValuesOneSplitDeep) {
    const function_signature in_context{.parameter_types = {&value_type, &value_type}, .return_type = &value_type};
    std::vector<example> context_rows;
    for (const int added : {10, 20, 30, 40})
        context_rows.push_back(example{.inputs = {std::any(0), std::any(added)}, .output = std::any(added)});
    context_rows.push_back(example{.inputs = {std::any(1), std::any(10)}, .output = std::any(11)});
    // On (context, digit, folded rest): the digit plus the rest.
    const definition_t summed_step = make_callable("summed", [](const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[1]) + std::any_cast<int>(arguments[2]));
    });
    const function_signature step_signature{.parameter_types = {&value_type, &value_type, &value_type},
                                            .return_type = &value_type};
    std::vector<std::vector<int>> handed;
    EXPECT_CALL(solve_model, solve(step_signature, _, 500u))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
            for (const example& step_row : step_rows)
                handed.push_back({std::any_cast<int>(step_row.inputs[0]), std::any_cast<int>(step_row.inputs[1]),
                                  std::any_cast<int>(step_row.inputs[2]), std::any_cast<int>(step_row.output)});
            return summed_step;
        });
    const definition_t partial = make_step("partial", 0);
    EXPECT_CALL(make_partial, make_partial(_, 1)).WillOnce(Return(partial));
    EXPECT_EQ(sut.synthesize(in_context, context_rows), made);
    EXPECT_EQ(handed.front(), (std::vector<int>{10, 1, 10, 11}));
}

TEST_F(RecursionSynthesizerTest, ADeeperValueGivesTheStepItsChildFoldedByTheStepOfTheDepthBefore) {
    const std::vector<example> summed_rows{row(0, 0), row(3, 3), row(45, 9), row(678, 21)};
    // On (digit, folded rest): the digit alone.
    const definition_t digit_step =
        make_callable("digit", [](const std::any* arguments) { return arguments[0]; });
    const definition_t summed_step = make_step("summed", 0);
    std::vector<std::vector<int>> handed;
    {
        ::testing::InSequence in_order;
        EXPECT_CALL(solve_model, solve(_, _, _)).WillOnce(Return(digit_step));
        EXPECT_CALL(solve_model, solve(_, _, _))
            .WillOnce([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
                for (const example& step_row : step_rows)
                    handed.push_back({std::any_cast<int>(step_row.inputs[0]), std::any_cast<int>(step_row.inputs[1]),
                                      std::any_cast<int>(step_row.output)});
                return summed_step;
            });
    }
    EXPECT_EQ(sut.synthesize(signature, summed_rows), made);
    EXPECT_EQ(handed, (std::vector<std::vector<int>>{{3, 0, 3}, {5, 4, 9}}));
    EXPECT_EQ(handed_names, (std::vector<std::string>{"fold", "summed", "literal"}));
}

TEST_F(RecursionSynthesizerTest, OfAResultWithManyValuesTheElementsAreTriedOnTheValuesTheOutputsTake) {
    const std::vector<example> summed_rows{row(0, 0), row(3, 3), row(45, 9), row(678, 21)};
    const definition_t digit_step =
        make_callable("digit", [](const std::any* arguments) { return arguments[0]; });
    const definition_t plus = make_step("plus", 0);
    sut_t combining{collect_candidates, synthesize_lookup, solve_model, count_size, split_value,
                    print_value, compare_values, unwrap_definition, make_literal, make_partial, inline_call,
                    write_term, make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                    std::map<const type*, definition_t>{{&value_type, fold}},
                    std::map<const type*, std::vector<definition_t>>{{&value_type, {plus}}},
                    std::map<const type*, std::vector<std::any>>{}, inferred, 100, 6, 12, 500};
    const definition_t summed_step = make_step("summed", 0);
    std::vector<std::vector<int>> handed;
    EXPECT_CALL(solve_model, solve(_, _, _))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
            if (step_rows.size() == 1) return digit_step;
            if (step_rows.size() < 3) return definition_t();
            for (const example& step_row : step_rows)
                handed.push_back({std::any_cast<int>(step_row.inputs[0]), std::any_cast<int>(step_row.inputs[1]),
                                  std::any_cast<int>(step_row.output)});
            return summed_step;
        });
    term combined_term{.content = term::param{.index = 0}};
    ON_CALL(write_term, write_term(_, _)).WillByDefault([&](std::vector<const type*>, const term& built) {
        if (std::get<term::call>(built.content).definition == plus) combined_term = built;
        return written;
    });
    ON_CALL(make_definition, make_definition(_, _))
        .WillByDefault([&](std::string name, std::shared_ptr<expression>) -> definition_t {
            return name == "combined" ? make_step("combined", 0) : made;
        });
    EXPECT_EQ(combining.synthesize(signature, summed_rows), made);
    EXPECT_EQ(handed, (std::vector<std::vector<int>>{{3, 0, 3}, {5, 4, 9}, {8, 13, 21}}));
    const term::call& outer = std::get<term::call>(combined_term.content);
    EXPECT_EQ(std::get<term::call>(outer.children[0].content).definition, digit_step);
    EXPECT_EQ(std::get<term::param>(outer.children[1].content).index, 1u);
}

TEST_F(RecursionSynthesizerTest, AStepSolvedNoSmallerThanACombinedStepThatFoldsEveryRowEndsItsInduction) {
    const std::vector<example> summed_rows{row(0, 0), row(3, 3), row(45, 9), row(678, 21)};
    const definition_t digit_step =
        make_callable("digit", [](const std::any* arguments) { return arguments[0]; });
    const definition_t plus = make_step("plus", 0);
    sut_t combining{collect_candidates, synthesize_lookup, solve_model, count_size, split_value,
                    print_value, compare_values, unwrap_definition, make_literal, make_partial, inline_call,
                    write_term, make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                    std::map<const type*, definition_t>{{&value_type, fold}},
                    std::map<const type*, std::vector<definition_t>>{{&value_type, {plus}}},
                    std::map<const type*, std::vector<std::any>>{}, inferred, 100, 6, 12, 500};
    const definition_t combined_step = make_callable("combined", [](const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
    });
    ON_CALL(make_definition, make_definition(_, _))
        .WillByDefault([&](std::string name, std::shared_ptr<expression>) -> definition_t {
            return name == "combined" ? combined_step : made;
        });
    ON_CALL(count_size, count_size(_)).WillByDefault(Return(9));
    const definition_t memorized = make_callable("memorized", [](const std::any*) { return std::any(0); });
    std::vector<size_t> handed_sizes;
    EXPECT_CALL(solve_model, solve(_, _, _))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
            handed_sizes.push_back(step_rows.size());
            return step_rows.size() == 1 ? digit_step : memorized;
        });
    EXPECT_EQ(combining.synthesize(signature, summed_rows), made);
    // The element, the combined step induced at the deepest, the step one split deep and the next depth: no deeper.
    EXPECT_EQ(handed_sizes, (std::vector<size_t>{1, 3, 1, 2}));
}

TEST_F(RecursionSynthesizerTest, AStepTakingAnArgumentOfATypeNotGivenIsNotSolved) {
    sut_t typed{collect_candidates, synthesize_lookup, solve_model, count_size, split_value,
                print_value, compare_values, unwrap_definition, make_literal, make_partial, inline_call,
                write_term, make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                std::map<const type*, definition_t>{{&value_type, fold}},
                std::map<const type*, std::vector<definition_t>>{}, std::map<const type*, std::vector<std::any>>{},
                std::set<const type*>{}, 100, 6, 12, 500};
    const std::vector<example> summed_rows{row(0, 0), row(3, 3), row(45, 9), row(678, 21)};
    EXPECT_CALL(solve_model, solve(_, _, _)).Times(0);
    EXPECT_EQ(typed.synthesize(signature, summed_rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, TwoRowsGivingTheStepOneInputTwoOutputsGiveNothing) {
    const std::vector<example> clashing_rows{row(0, 0), row(1, 1), row(2, 1), row(11, 5), row(21, 6)};
    const definition_t one_step = make_callable("one", [](const std::any*) { return std::any(1); });
    const function_signature step_signature{.parameter_types = {&value_type, &value_type},
                                            .return_type = &value_type};
    EXPECT_CALL(solve_model, solve(_, _, _)).WillRepeatedly(Return(nullptr));
    EXPECT_CALL(solve_model, solve(step_signature, _, _)).WillOnce(Return(one_step));
    EXPECT_EQ(sut.synthesize(signature, clashing_rows), nullptr);
}

TEST_F(RecursionSynthesizerTest, FailingThatTheStepIsSolvedWithTheWholeValueAsItsLastContext) {
    std::vector<example> scaled_rows;
    for (const int number : {0, 1, 2, 12, 31, 40})
        scaled_rows.push_back(row(number, number * (number >= 10 ? 2 : number > 0 ? 1 : 0)));
    const definition_t digit_step =
        make_callable("digit", [](const std::any* arguments) { return arguments[0]; });
    // On (whole value, digit, folded rest): the rest plus the whole value, so n times its digit count.
    const definition_t whole_step = make_callable("whole", [](const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[2]));
    });
    const function_signature step_signature{.parameter_types = {&value_type, &value_type},
                                            .return_type = &value_type};
    const function_signature whole_signature{.parameter_types = {&value_type, &value_type, &value_type},
                                             .return_type = &value_type};
    {
        ::testing::InSequence in_order;
        EXPECT_CALL(solve_model, solve(step_signature, _, _)).WillOnce(Return(digit_step));
        EXPECT_CALL(solve_model, solve(step_signature, _, _)).WillOnce(Return(nullptr));
        EXPECT_CALL(solve_model, solve(whole_signature, _, _))
            .WillRepeatedly([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
                EXPECT_EQ(std::any_cast<int>(step_rows.front().inputs[0]), 1);
                return whole_step;
            });
    }
    const definition_t partial = make_step("partial", 0);
    EXPECT_CALL(make_partial, make_partial(_, 1)).WillOnce(Return(partial));
    std::vector<size_t> fold_params;
    ON_CALL(write_term, write_term(_, _)).WillByDefault([&](std::vector<const type*>, const term& built) {
        const term::call& call = std::get<term::call>(built.content);
        if (call.definition != fold) return written;
        const term::call& stepped = std::get<term::call>(call.children[0].content);
        EXPECT_EQ(stepped.definition, partial);
        fold_params = {std::get<term::param>(stepped.children[1].content).index,
                       std::get<term::param>(call.children[2].content).index};
        return written;
    });
    EXPECT_EQ(sut.synthesize(signature, scaled_rows), made);
    EXPECT_EQ(fold_params, (std::vector<size_t>{0, 0}));
}

TEST_F(RecursionSynthesizerTest, TheStepWithTheWholeValueAsItsLastContextIsCombinedByNoCombiner) {
    std::vector<example> scaled_rows;
    for (const int number : {0, 1, 2, 12, 31, 40})
        scaled_rows.push_back(row(number, number * (number >= 10 ? 2 : number > 0 ? 1 : 0)));
    const definition_t plus = make_step("plus", 0);
    sut_t combining{collect_candidates, synthesize_lookup, solve_model, count_size, split_value,
                    print_value, compare_values, unwrap_definition, make_literal, make_partial, inline_call,
                    write_term, make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                    std::map<const type*, definition_t>{{&value_type, fold}},
                    std::map<const type*, std::vector<definition_t>>{{&value_type, {plus}}},
                    std::map<const type*, std::vector<std::any>>{}, inferred, 100, 6, 12, 500};
    const definition_t whole_step = make_callable("whole", [](const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[2]));
    });
    const function_signature whole_signature{.parameter_types = {&value_type, &value_type, &value_type},
                                             .return_type = &value_type};
    ON_CALL(solve_model, solve(_, _, _)).WillByDefault(Return(nullptr));
    ON_CALL(solve_model, solve(whole_signature, _, _)).WillByDefault(Return(whole_step));
    ON_CALL(make_partial, make_partial(_, _)).WillByDefault(Return(make_step("partial", 0)));
    size_t combined = 0;
    ON_CALL(write_term, write_term(_, _)).WillByDefault([&](std::vector<const type*>, const term& built) {
        if (std::get<term::call>(built.content).definition == plus) ++combined;
        return written;
    });
    EXPECT_EQ(combining.synthesize(signature, scaled_rows), made);
    EXPECT_EQ(combined, 0u);
}

TEST_F(RecursionSynthesizerTest, OfAResultWithFewValuesTheElementIsSolvedOnTheValuesEveryRowForces) {
    // Whether a number has the digit 7, as 0 or 1: the largest of each digit's element and its rest's.
    const std::vector<example> seven_rows{row(0, 0), row(7, 1), row(2, 0), row(12, 0), row(17, 1)};
    const definition_t larger = make_callable("larger", [](const std::any* arguments) {
        return std::any(std::max(std::any_cast<int>(arguments[0]), std::any_cast<int>(arguments[1])));
    });
    sut_t forcing{collect_candidates, synthesize_lookup, solve_model, count_size, split_value, print_value,
                  compare_values, unwrap_definition, make_literal, make_partial, inline_call, write_term,
                  make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                  std::map<const type*, definition_t>{{&value_type, fold}},
                  std::map<const type*, std::vector<definition_t>>{{&value_type, {larger}}},
                  std::map<const type*, std::vector<std::any>>{{&value_type, {std::any(0), std::any(1)}}},
                  inferred, 100, 6, 12,
                  500};
    std::vector<std::vector<std::vector<int>>> handed;
    EXPECT_CALL(solve_model, solve(_, _, _))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
            std::vector<std::vector<int>> rows_handed;
            for (const example& step_row : step_rows)
                rows_handed.push_back({std::any_cast<int>(step_row.inputs[0]),
                                       std::any_cast<int>(step_row.inputs[1]), std::any_cast<int>(step_row.output)});
            handed.push_back(rows_handed);
            return definition_t();
        });
    EXPECT_EQ(forcing.synthesize(signature, seven_rows), nullptr);
    EXPECT_THAT(handed, ::testing::Contains(std::vector<std::vector<int>>{{1, 0, 0}, {2, 0, 0}, {7, 0, 1}}));
}

TEST_F(RecursionSynthesizerTest, ARowNoAssignmentOfItsElementsFoldsToGivesNoElement) {
    // 1 alone gives 0 but 11 gives 1: no element of 1 folds both. (With the whole value as context they differ.)
    const std::vector<example> clashing_rows{row(0, 0), row(1, 0), row(11, 1)};
    const definition_t larger = make_callable("larger", [](const std::any* arguments) {
        return std::any(std::max(std::any_cast<int>(arguments[0]), std::any_cast<int>(arguments[1])));
    });
    sut_t forcing{collect_candidates, synthesize_lookup, solve_model, count_size, split_value, print_value,
                  compare_values, unwrap_definition, make_literal, make_partial, inline_call, write_term,
                  make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                  std::map<const type*, definition_t>{{&value_type, fold}},
                  std::map<const type*, std::vector<definition_t>>{{&value_type, {larger}}},
                  std::map<const type*, std::vector<std::any>>{{&value_type, {std::any(0), std::any(1)}}},
                  inferred, 100, 6, 12,
                  500};
    std::vector<size_t> handed_sizes;
    EXPECT_CALL(solve_model, solve(_, _, _))
        .WillRepeatedly([&](const function_signature& step_signature, const std::vector<example>& step_rows,
                            size_t) {
            if (step_signature.parameter_types.size() == 2) handed_sizes.push_back(step_rows.size());
            return definition_t();
        });
    EXPECT_EQ(forcing.synthesize(signature, clashing_rows), nullptr);
    EXPECT_THAT(handed_sizes, ::testing::Each(1u));
}

TEST_F(RecursionSynthesizerTest, ARowWhoseElementsNoRowForcesChoosesTheAssignmentWhoseElementIsSmallest) {
    // 37 has the digit 7, but its 3 and 7 are each seen nowhere else: the element of 7 alone being 1 is smallest.
    const std::vector<example> seven_rows{row(0, 0), row(2, 0), row(37, 1)};
    const definition_t larger = make_callable("larger", [](const std::any* arguments) {
        return std::any(std::max(std::any_cast<int>(arguments[0]), std::any_cast<int>(arguments[1])));
    });
    const definition_t seven = make_callable("seven", [](const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) == 7 ? 1 : 0);
    });
    const definition_t memorized = make_callable("memorized", [](const std::any*) { return std::any(0); });
    sut_t choosing{collect_candidates, synthesize_lookup, solve_model, count_size, split_value, print_value,
                   compare_values, unwrap_definition, make_literal, make_partial, inline_call, write_term,
                   make_definition, &value_type, std::vector<const type*>{&value_type}, 1,
                   std::map<const type*, definition_t>{{&value_type, fold}},
                   std::map<const type*, std::vector<definition_t>>{{&value_type, {larger}}},
                   std::map<const type*, std::vector<std::any>>{{&value_type, {std::any(0), std::any(1)}}},
                   inferred, 100, 6,
                   12, 500};
    ON_CALL(count_size, count_size(_)).WillByDefault(Return(9));
    ON_CALL(count_size, count_size(::testing::Ref(*seven->expression))).WillByDefault(Return(1));
    std::vector<std::vector<std::vector<int>>> handed;
    EXPECT_CALL(solve_model, solve(_, _, _))
        .WillRepeatedly([&](const function_signature&, const std::vector<example>& step_rows, size_t) {
            std::vector<std::vector<int>> rows_handed;
            for (const example& step_row : step_rows)
                rows_handed.push_back({std::any_cast<int>(step_row.inputs[0]),
                                       std::any_cast<int>(step_row.inputs[1]), std::any_cast<int>(step_row.output)});
            handed.push_back(rows_handed);
            const bool seven_alone = rows_handed == std::vector<std::vector<int>>{{2, 0, 0}, {3, 0, 0}, {7, 0, 1}};
            return seven_alone ? seven : memorized;
        });
    std::vector<definition_t> elements_combined;
    ON_CALL(write_term, write_term(_, _)).WillByDefault([&](std::vector<const type*>, const term& built) {
        const term::call& call = std::get<term::call>(built.content);
        if (call.definition == larger)
            elements_combined.push_back(std::get<term::call>(call.children[0].content).definition);
        return written;
    });
    choosing.synthesize(signature, seven_rows);
    EXPECT_THAT(elements_combined, ::testing::Contains(seven));
    EXPECT_THAT(handed, ::testing::Contains(std::vector<std::vector<int>>{{2, 0, 0}, {3, 0, 0}, {7, 0, 1}}));
    EXPECT_THAT(handed, ::testing::Contains(std::vector<std::vector<int>>{{2, 0, 0}, {3, 0, 1}, {7, 0, 1}}));
}
