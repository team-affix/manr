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
#include "synthesizers/list_enumerated_sum_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using bank_t = std::vector<banked_term>;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockEnumerateTerms {
    MOCK_METHOD(const bank_t&, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature list → integer over the rows [2, 1] → 9, [3] → 8, [] → 1: one plus the sum of 2x + 1. The elements, in
// the order first seen, are 2, 1, 3. The bank holds `double_x` (4, 2, 6; it misses every row by a different amount)
// and then `odd` (5, 3, 7). The literal maker names each literal by its value; the term writer prints its term into
// `handed`, and the definition maker names what it makes as asked.
struct ListEnumeratedSumSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type list_type{.content = std::type_index(typeid(integer_list))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    std::shared_ptr<const function_definition> add = make_named("add");
    std::shared_ptr<const function_definition> map = make_named("map");
    std::shared_ptr<const function_definition> fold = make_named("fold");
    list_enumerated_sum_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockMakeLiteral>, NiceMock<MockWriteTerm>,
                                    NiceMock<MockMakeDefinition>>
        sut{enumerate_terms, make_literal, write_term, make_definition, &integer_type, &list_type, add, map, fold};

    function_signature signature{.parameter_types = {&list_type}, .return_type = &integer_type};
    std::vector<example> rows{make_row({2, 1}, 9), make_row({3}, 8), make_row({}, 1)};
    bank_t bank{make_banked("double_x", &integer_type, {4, 2, 6}), make_banked("odd", &integer_type, {5, 3, 7})};
    std::vector<std::string> handed;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _)).WillByDefault(ReturnRef(bank));
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([](const type*, std::any value) {
            return make_named(std::any_cast<const integer&>(value).str());
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            handed.push_back(print_term(built));
            return std::make_shared<expression>(::expression{.parameter_types = {}, .root = 0, .nodes = {}});
        });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([](std::string name, std::shared_ptr<expression>) { return make_named(std::move(name)); });
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static banked_term make_banked(std::string name, const type* value_type, std::vector<int> values) {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(integer(value)));
        return banked_term{.built = term{.content = term::call{.definition = make_named(std::move(name)),
                                                               .children = {}}},
                           .value_type = value_type,
                           .values = std::move(held),
                           .size = 3};
    }
    static example make_row(std::vector<int> elements, int output) {
        integer_list list;
        for (const int element : elements)
            list.push_back(integer(element));
        return example{.inputs = {std::any(std::move(list))}, .output = std::any(integer(output))};
    }
    static std::string print_term(const term& printed) {
        if (const term::param* const param = std::get_if<term::param>(&printed.content))
            return "x" + std::to_string(param->index);
        if (const term::reference* const reference = std::get_if<term::reference>(&printed.content))
            return "&" + reference->definition->name;
        const term::call& call = std::get<term::call>(printed.content);
        std::string text = call.definition->name;
        if (call.children.empty()) return text;
        text += "(";
        for (size_t index = 0; index < call.children.size(); ++index)
            text += (index == 0 ? "" : ",") + print_term(call.children[index]);
        return text + ")";
    }
};

}

TEST_F(ListEnumeratedSumSynthesizerTest, ANonIntegerReturnTypeGivesNothing) {
    signature.return_type = &list_type;
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, NoListInputGivesNothing) {
    signature.parameter_types = {&integer_type};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {example{.inputs = {std::any(integer(2))}, .output = std::any(integer(1))}}),
              nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, OnlyEmptyListsGiveNothing) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {make_row({}, 1), make_row({}, 1)}), nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, TermsAreEnumeratedOnTheDistinctElementsInTheOrderFirstSeen) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(std::vector<const type*>{&integer_type}, _))
        .WillOnce([this](const std::vector<const type*>&, const inputs_t& inputs) -> const bank_t& {
            EXPECT_EQ(inputs.size(), 3u);
            EXPECT_EQ(std::any_cast<const integer&>(inputs[0][0]), integer(2));
            EXPECT_EQ(std::any_cast<const integer&>(inputs[1][0]), integer(1));
            EXPECT_EQ(std::any_cast<const integer&>(inputs[2][0]), integer(3));
            return bank;
        });
    sut.synthesize(signature, rows);
}

TEST_F(ListEnumeratedSumSynthesizerTest, TheFirstTermEveryRowSumsToFromOneConstantIsTheElementFunction) {
    const std::shared_ptr<const function_definition> made = sut.synthesize(signature, rows);
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(made->name, "summed");
    EXPECT_EQ(handed, (std::vector<std::string>{"odd", "fold(&add,1,map(&element,x0))"}));
}

TEST_F(ListEnumeratedSumSynthesizerTest, ATermOfAnotherTypeIsSkipped) {
    bank.insert(bank.begin(), make_banked("flag", &boolean_type, {5, 3, 7}));
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed.front(), "odd");
}

TEST_F(ListEnumeratedSumSynthesizerTest, NoTermThatFitsEveryRowGivesNothing) {
    bank.pop_back();
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
    EXPECT_TRUE(handed.empty());
}

TEST_F(ListEnumeratedSumSynthesizerTest, TheListInputIsFoundAmongTheInputs) {
    signature.parameter_types = {&integer_type, &list_type};
    for (example& row : rows)
        row.inputs.insert(row.inputs.begin(), std::any(integer(0)));
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed.back(), "fold(&add,1,map(&element,x1))");
}
