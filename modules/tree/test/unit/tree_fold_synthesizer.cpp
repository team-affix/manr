#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/tree_fold_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/integer_tree.hpp"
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
struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(definition_t, make_literal, (const type*, const std::any&), ());
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>), ());
};

using sut_t = tree_fold_synthesizer<NiceMock<MockCollectCandidates>, NiceMock<MockSynthesizeLookup>,
                                    NiceMock<MockPrintValue>,
                                    NiceMock<MockCompareValues>, NiceMock<MockMakeLiteral>, NiceMock<MockWriteTerm>,
                                    NiceMock<MockMakeDefinition>>;

// A tree's size over the rows . → 0, (. 4 .) → 1, (. 7 .) → 1, ((. 4 .) 2 .) → 2 and ((. 4 .) 9 (. 7 .)) → 3, and
// (. 5 ((. 4 .) 2 .)) → 3, whose right subtree is a row and whose left is the empty tree. Values print by a key the
// fixture keeps per tree and compare as integers; candidates are steps with real callables.
struct TreeFoldSynthesizerTest : public ::testing::Test {
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockSynthesizeLookup> synthesize_lookup;
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type integer_type{.content = std::type_index(typeid(integer))};
    type tree_type{.content = std::type_index(typeid(integer_tree))};
    type list_type{.content = std::type_index(typeid(std::vector<integer>))};
    definition_t fold = make_step("fold", 0);
    sut_t sut{collect_candidates, synthesize_lookup, print_value, compare_values, make_literal, write_term,
              make_definition, &integer_type, &tree_type,
              std::map<const type*, definition_t>{{&integer_type, fold}}, 100};

    integer_tree empty{.node = nullptr};
    integer_tree four = make_node(empty, 4, empty);
    integer_tree seven = make_node(empty, 7, empty);
    integer_tree two = make_node(four, 2, empty);
    integer_tree nine = make_node(four, 9, seven);
    integer_tree five = make_node(empty, 5, two);
    function_signature signature{.parameter_types = {&tree_type}, .return_type = &integer_type};
    std::vector<example> rows{row(empty, 0), row(four, 1), row(seven, 1), row(two, 2), row(nine, 3), row(five, 3)};
    definition_t literal = make_step("literal", 0);
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    definition_t made = make_step("folded", 0);
    std::vector<std::string> handed_names;

    void SetUp() override {
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            if (value.type() == typeid(integer)) return std::any_cast<const integer&>(value).str();
            return print_tree(std::any_cast<const integer_tree&>(value));
        });
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<const integer&>(left) == std::any_cast<const integer&>(right);
            });
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault(Return(literal));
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
    static std::string print_tree(const integer_tree& tree) {
        if (tree.node == nullptr) return ".";
        return "(" + print_tree(tree.node->left) + " " + tree.node->value.str() + " " + print_tree(tree.node->right) +
               ")";
    }
    static integer_tree make_node(integer_tree left, int value, integer_tree right) {
        return integer_tree{.node = std::make_shared<const integer_tree_node>(
                                integer_tree_node{.value = integer(value), .left = left, .right = right})};
    }
    static example row(integer_tree tree, int output) {
        return example{.inputs = {std::any(tree)}, .output = std::any(integer(output))};
    }
    // A step giving left + right + `added`.
    static definition_t make_step(std::string name, int added) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name),
            .function_type = nullptr,
            .callable = [added](record&, size_t&, const std::any* arguments) -> std::any {
                return std::any(integer(std::any_cast<const integer&>(arguments[1]) +
                                        std::any_cast<const integer&>(arguments[2]) + added));
            },
            .expression = nullptr});
    }
};

}

TEST_F(TreeFoldSynthesizerTest, AFunctionOfAnythingButOneTreeGivesNothing) {
    const function_signature of_two{.parameter_types = {&tree_type, &tree_type}, .return_type = &integer_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(of_two, rows), nullptr);
}

TEST_F(TreeFoldSynthesizerTest, AnOutputTypeWithNoFoldGivesNothing) {
    const function_signature to_list{.parameter_types = {&tree_type}, .return_type = &list_type};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(to_list, rows), nullptr);
}

TEST_F(TreeFoldSynthesizerTest, RowsWithoutTheEmptyTreeGiveNothing) {
    rows.erase(rows.begin());
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(TreeFoldSynthesizerTest, TheStepIsHandedEveryNodeWhoseSubtreesAreRows) {
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([this](const function_signature& step_signature, const std::vector<example>& step_rows) {
            EXPECT_EQ(step_signature.parameter_types,
                      (std::vector<const type*>{&integer_type, &integer_type, &integer_type}));
            EXPECT_EQ(step_signature.return_type, &integer_type);
            EXPECT_EQ(step_rows.size(), 5u);
            const example& last = step_rows[2];
            EXPECT_EQ(std::any_cast<integer>(last.inputs[0]), integer(5));
            EXPECT_EQ(std::any_cast<integer>(last.inputs[1]), integer(0));
            EXPECT_EQ(std::any_cast<integer>(last.inputs[2]), integer(2));
            EXPECT_EQ(std::any_cast<integer>(last.output), integer(3));
            return std::vector<definition_t>{};
        })
        .WillRepeatedly(Return(std::vector<definition_t>{}));
    sut.synthesize(signature, rows);
}

TEST_F(TreeFoldSynthesizerTest, ANodeWithASubtreeThatIsNoRowGivesTheStepNoRow) {
    rows = {row(empty, 0), row(make_node(seven, 1, empty), 2)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(TreeFoldSynthesizerTest, AStepThatFoldsEveryRowIsWrittenAsAFoldFromTheEmptyTreesOutput) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_step("count", 1)}));
    EXPECT_CALL(make_literal, make_literal(&integer_type, _)).WillOnce([this](const type*, const std::any& base) {
        EXPECT_EQ(std::any_cast<integer>(base), integer(0));
        return literal;
    });
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("folded", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed_names, (std::vector<std::string>{"fold", "count", "literal"}));
}

TEST_F(TreeFoldSynthesizerTest, AStepThatMissesARowWhenFoldedIsSkipped) {
    ON_CALL(collect_candidates, collect_candidates(_, _))
        .WillByDefault(Return(std::vector<definition_t>{make_step("double", 2), make_step("count", 1)}));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed_names[1], "count");
}

TEST_F(TreeFoldSynthesizerTest, AStepThatFailsIsSkipped) {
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

TEST_F(TreeFoldSynthesizerTest, ANodeThatIsNoRowTakesItsOutputFromAStepRowSeenWithItsInputs) {
    rows = {row(empty, 0), row(four, 1), row(seven, 1), row(make_node(four, 3, empty), 2),
            row(make_node(make_node(seven, 3, empty), 9, empty), 3)};
    EXPECT_CALL(collect_candidates, collect_candidates(_, _))
        .WillOnce([](const function_signature&, const std::vector<example>& step_rows) {
            EXPECT_EQ(step_rows.size(), 4u);
            return std::vector<definition_t>{};
        })
        .WillRepeatedly(Return(std::vector<definition_t>{}));
    sut.synthesize(signature, rows);
}

TEST_F(TreeFoldSynthesizerTest, ANarrowerKeyIsTriedOnTheFewestArgumentsThatGiveOneOutputPerKey) {
    const definition_t table = make_step("table", 0);
    EXPECT_CALL(synthesize_lookup, synthesize(_, _))
        .WillOnce(Return(nullptr))
        .WillOnce([this, table](const function_signature& table_signature, const std::vector<example>& table_rows) {
            EXPECT_EQ(table_signature.parameter_types, (std::vector<const type*>{&integer_type}));
            EXPECT_EQ(table_rows.size(), 5u);
            return table;
        });
    const definition_t step = make_step("step", 1);
    EXPECT_CALL(write_term, write_term(_, _))
        .WillOnce([this, table](std::vector<const type*> parameter_types, const term& built) {
            EXPECT_EQ(parameter_types.size(), 3u);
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

TEST_F(TreeFoldSynthesizerTest, AKeyGivenTwoOutputsIsNotTabled) {
    rows = {row(empty, 0), row(four, 1), row(seven, 2)};
    EXPECT_CALL(synthesize_lookup, synthesize(_, _))
        .WillOnce(Return(nullptr))
        .WillOnce([this](const function_signature& table_signature, const std::vector<example>&) {
            EXPECT_EQ(table_signature.parameter_types, (std::vector<const type*>{&integer_type}));
            return nullptr;
        })
        .WillRepeatedly(Return(nullptr));
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
