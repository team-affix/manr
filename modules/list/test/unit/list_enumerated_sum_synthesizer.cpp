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

using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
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

// Signature list → integer over the rows [2, 1] → 9, [3] → 8, [] → 1: one plus the sum of 2x + 1. The source bank
// holds the input `x0` (size 1). The elements, in the order first seen, are 2, 1, 3. The element bank holds
// `double_x` (4, 2, 6; it misses every row by a different amount) and then `odd` (5, 3, 7). The literal maker names
// each literal by its value; the term writer prints its term into `handed`, and the definition maker names what it
// makes as asked.
struct ListEnumeratedSumSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_sources;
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
    list_enumerated_sum_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockEnumerateTerms>,
                                    NiceMock<MockMakeLiteral>, NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>
        sut{enumerate_sources, enumerate_terms, make_literal, write_term, make_definition, &integer_type, &list_type,
            add, map, fold, 3};

    function_signature signature{.parameter_types = {&list_type}, .return_type = &integer_type};
    std::vector<example> rows{make_row({2, 1}, 9), make_row({3}, 8), make_row({}, 1)};
    bank_t sources{make_source(term{.content = term::param{.index = 0}}, 1, rows)};
    bank_t bank{make_banked("double_x", &integer_type, {4, 2, 6}), make_banked("odd", &integer_type, {5, 3, 7})};
    std::vector<std::string> handed;

    void SetUp() override {
        ON_CALL(enumerate_sources, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(sources); });
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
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
    static default_banked_term make_banked(std::string name, const type* value_type, std::vector<int> values) {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(integer(value)));
        return default_banked_term{.built = term{.content = term::call{.definition = make_named(std::move(name)),
                                                               .children = {}}},
                           .value_type = value_type,
                           .values = std::move(held),
                           .size = 3};
    }
    default_banked_term make_source(term built, size_t size, const std::vector<example>& lists) {
        std::vector<std::any> held;
        for (const example& row : lists)
            held.push_back(row.inputs.back());
        return default_banked_term{.built = std::move(built), .value_type = &list_type, .values = std::move(held),
                           .size = size};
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
    EXPECT_CALL(enumerate_sources, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, SourcesAreEnumeratedOnTheInputsUnderTheSignature) {
    EXPECT_CALL(enumerate_sources, enumerate_terms(signature.parameter_types, _))
        .WillOnce([this](const std::vector<const type*>&, const inputs_t& inputs) -> shared_bank_t {
            EXPECT_EQ(inputs.size(), 3u);
            return std::make_shared<const bank_t>(sources);
        });
    sut.synthesize(signature, rows);
}

TEST_F(ListEnumeratedSumSynthesizerTest, NoListSourceGivesNothing) {
    sources = {make_banked("count", &integer_type, {2, 1, 0})};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, ASourceLargerThanTheLimitIsSkipped) {
    sources.front().size = 4;
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, ASourceOfOnlyEmptyListsIsSkipped) {
    const std::vector<example> empty{make_row({}, 1), make_row({}, 1)};
    sources = {make_source(term{.content = term::param{.index = 0}}, 1, empty)};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, empty), nullptr);
}

TEST_F(ListEnumeratedSumSynthesizerTest, ASourceWhoseElementsSumToTheOutputsIsFoldedWithoutAMap) {
    const std::vector<example> plain{make_row({2, 1}, 4), make_row({3}, 4), make_row({}, 1)};
    sources = {make_source(term{.content = term::param{.index = 0}}, 1, plain)};
    sut.synthesize(signature, plain);
    EXPECT_EQ(handed, (std::vector<std::string>{"fold(&add,1,x0)"}));
}

TEST_F(ListEnumeratedSumSynthesizerTest, TheFirstSourceSomeElementFunctionFitsIsTaken) {
    sources.insert(sources.begin(), make_source(make_banked("tail", &list_type, {}).built, 2,
                                                {make_row({9}, 0), make_row({9}, 0), make_row({9}, 0)}));
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed.back(), "fold(&add,1,map(&element,x0))");
}

TEST_F(ListEnumeratedSumSynthesizerTest, TermsAreEnumeratedOnTheDistinctElementsInTheOrderFirstSeen) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(std::vector<const type*>{&integer_type}, _))
        .WillOnce([this](const std::vector<const type*>&, const inputs_t& inputs) -> shared_bank_t {
            EXPECT_EQ(inputs.size(), 3u);
            EXPECT_EQ(std::any_cast<const integer&>(inputs[0][0]), integer(2));
            EXPECT_EQ(std::any_cast<const integer&>(inputs[1][0]), integer(1));
            EXPECT_EQ(std::any_cast<const integer&>(inputs[2][0]), integer(3));
            return std::make_shared<const bank_t>(bank);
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

TEST_F(ListEnumeratedSumSynthesizerTest, TheSourceTermIsWhatIsFolded) {
    sources = {make_source(make_banked("tail", &list_type, {}).built, 2, rows)};
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed.back(), "fold(&add,1,map(&element,tail))");
}
