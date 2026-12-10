#include <algorithm>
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
#include "synthesizers/list_zip_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

using bank_t = std::vector<default_banked_term>;
using shared_bank_t = std::shared_ptr<const bank_t>;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockEnumerateTerms {
    MOCK_METHOD(shared_bank_t, enumerate_terms, (const std::vector<const type*>&, const inputs_t&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature (list, list) → list over the rows ([3, -1], [2, 7, 5]) → [3, 7] and ([4], [9]) → [9]: the larger of the
// pairs in the same place. The source bank holds `x0` and `x1` (size 1 each). The pairs, in the order first seen, are
// (3, 2), (-1, 7), (4, 9). The pair bank holds `sum` and then `larger`, each computed on the pairs it is handed (any
// other name gives the first of the pair). The term writer prints
// its term into `handed`, and the definition maker names what it makes as asked.
struct ListZipSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_sources;
    NiceMock<MockEnumerateTerms> enumerate_pairs;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type integer_type{.content = std::type_index(typeid(integer))};
    type list_type{.content = std::type_index(typeid(integer_list))};
    std::shared_ptr<const function_definition> zip_with = make_named("zip_with");
    list_zip_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockEnumerateTerms>, NiceMock<MockWriteTerm>,
                         NiceMock<MockMakeDefinition>>
        sut{enumerate_sources, enumerate_pairs, write_term, make_definition, &integer_type, &list_type, zip_with, 2};

    function_signature signature{.parameter_types = {&list_type, &list_type}, .return_type = &list_type};
    std::vector<example> rows{make_row({3, -1}, {2, 7, 5}, {3, 7}), make_row({4}, {9}, {9})};
    bank_t sources{make_source("x0", 1, {{3, -1}, {4}}), make_source("x1", 1, {{2, 7, 5}, {9}})};
    std::vector<std::pair<std::string, const type*>> pair_terms{{"sum", &integer_type}, {"larger", &integer_type}};
    bank_t bank;
    std::vector<std::string> handed;

    void SetUp() override {
        ON_CALL(enumerate_sources, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(sources); });
        ON_CALL(enumerate_pairs, enumerate_terms(_, _))
            .WillByDefault([this](const std::vector<const type*>&, const inputs_t& pairs) -> shared_bank_t {
                return compute_bank(pairs);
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
    shared_bank_t compute_bank(const inputs_t& pairs) {
        bank.clear();
        for (const auto& [name, value_type] : pair_terms) {
            std::vector<int> values;
            for (const std::vector<std::any>& pair : pairs) {
                const int first = std::any_cast<const integer&>(pair[0]).convert_to<int>();
                const int second = std::any_cast<const integer&>(pair[1]).convert_to<int>();
                values.push_back(name == "sum" ? first + second : name == "larger" ? std::max(first, second) : first);
            }
            bank.push_back(make_banked(name, value_type, values));
        }
        return std::make_shared<const bank_t>(bank);
    }
    static integer_list make_list(std::vector<int> elements) {
        integer_list list;
        for (const int element : elements)
            list.push_back(integer(element));
        return list;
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
    default_banked_term make_source(std::string name, size_t size, std::vector<std::vector<int>> lists) {
        std::vector<std::any> held;
        for (std::vector<int>& list : lists)
            held.push_back(std::any(make_list(std::move(list))));
        return default_banked_term{.built = term{.content = term::call{.definition = make_named(std::move(name)),
                                                               .children = {}}},
                           .value_type = &list_type,
                           .values = std::move(held),
                           .size = size};
    }
    static example make_row(std::vector<int> left, std::vector<int> right, std::vector<int> output) {
        return example{.inputs = {std::any(make_list(std::move(left))), std::any(make_list(std::move(right)))},
                       .output = std::any(make_list(std::move(output)))};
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

TEST_F(ListZipSynthesizerTest, ANonListReturnTypeGivesNothing) {
    signature.return_type = &integer_type;
    EXPECT_CALL(enumerate_sources, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListZipSynthesizerTest, TheSmallestEnumeratedFunctionOfThePairsIsZippedOverTheSmallestSources) {
    const std::shared_ptr<const function_definition> made = sut.synthesize(signature, rows);
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(made->name, "zipped");
    EXPECT_EQ(handed, (std::vector<std::string>{"larger", "zip_with(&paired,x0,x1)"}));
}

TEST_F(ListZipSynthesizerTest, TheFunctionIsEnumeratedOnTheDistinctPairsInTheOrderFirstSeen) {
    inputs_t last;
    EXPECT_CALL(enumerate_pairs, enumerate_terms(std::vector<const type*>{&integer_type, &integer_type}, _))
        .WillRepeatedly([this, &last](const std::vector<const type*>&, const inputs_t& inputs) -> shared_bank_t {
            last = inputs;
            return compute_bank(inputs);
        });
    sut.synthesize(signature, rows);
    ASSERT_EQ(last.size(), 3u);
    EXPECT_EQ(std::any_cast<const integer&>(last[1][0]), integer(-1));
    EXPECT_EQ(std::any_cast<const integer&>(last[1][1]), integer(7));
}

TEST_F(ListZipSynthesizerTest, AnOutputNotAsLongAsTheShorterListRulesOutThePair) {
    rows[1].output = std::any(make_list({}));
    EXPECT_CALL(enumerate_pairs, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListZipSynthesizerTest, OneEqualPairGivingTwoIntegersRulesOutThePair) {
    rows[1] = make_row({3}, {2}, {4});
    sources = {make_source("x0", 1, {{3, -1}, {3}}), make_source("x1", 1, {{2, 7, 5}, {2}})};
    EXPECT_CALL(enumerate_pairs, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListZipSynthesizerTest, OnlyEmptyOutputsRuleOutThePair) {
    sources = {make_source("x0", 1, {{}, {}})};
    rows = {make_row({}, {1}, {}), make_row({}, {2}, {})};
    EXPECT_CALL(enumerate_pairs, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}

TEST_F(ListZipSynthesizerTest, NoFunctionThatFitsEveryPairGivesNothing) {
    pair_terms.pop_back();
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
    EXPECT_TRUE(handed.empty());
}

TEST_F(ListZipSynthesizerTest, ASourceLargerThanTheLimitIsNotZipped) {
    sources = {make_source("big", 3, {{3, -1}, {4}}), make_source("x1", 1, {{2, 7, 5}, {9}})};
    sut.synthesize(signature, rows);
    EXPECT_TRUE(handed.empty());
}

TEST_F(ListZipSynthesizerTest, AFunctionTermOfAnotherTypeIsSkipped) {
    pair_terms.insert(pair_terms.begin(), {"larger", &list_type});
    sut.synthesize(signature, rows);
    EXPECT_EQ(handed.front(), "larger");
}
