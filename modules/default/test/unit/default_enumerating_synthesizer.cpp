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
#include "synthesizers/default_enumerating_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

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
struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Signature int → int over the rows 1 → 2, 2 → 3, 5 → 6. Values are ints and compare as such. The bank is a fixture
// member the enumerator hands back; terms are named calls with no children, so the written one is told by its name.
struct DefaultEnumeratingSynthesizerTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    default_enumerating_synthesizer<NiceMock<MockEnumerateTerms>, NiceMock<MockCompareValues>, NiceMock<MockWriteTerm>,
                            NiceMock<MockMakeDefinition>>
        sut{enumerate_terms, compare_values, write_term, make_definition};

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type unary_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<example> rows{example{.inputs = {std::any(1)}, .output = std::any(2)},
                              example{.inputs = {std::any(2)}, .output = std::any(3)},
                              example{.inputs = {std::any(5)}, .output = std::any(6)}};
    bank_t bank;
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    std::shared_ptr<const function_definition> made = make_named("enumerated");
    std::string handed;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            handed = std::get<term::call>(built.content).definition->name;
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static default_banked_term make_banked(std::string name, const type* value_type, std::vector<int> values) {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(value));
        return default_banked_term{
            .built = term{.content = term::call{.definition = make_named(std::move(name)), .children = {}}},
            .value_type = value_type,
            .values = std::move(held),
            .size = 1};
    }
};

}

TEST_F(DefaultEnumeratingSynthesizerTest, NoRowsGiveNothing) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(DefaultEnumeratingSynthesizerTest, AFunctionTypedOutputGivesNothing) {
    const function_signature gives_function{.parameter_types = {&int_type}, .return_type = &unary_type};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(gives_function, rows), nullptr);
}

TEST_F(DefaultEnumeratingSynthesizerTest, EnumeratesOverTheParameterTypesAndTheRowsInputs) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(signature.parameter_types, _))
        .WillOnce([this](const std::vector<const type*>&, const inputs_t& inputs) -> shared_bank_t {
            EXPECT_EQ(inputs.size(), 3u);
            EXPECT_EQ(std::any_cast<int>(inputs[2][0]), 5);
            return std::make_shared<const bank_t>(bank);
        });
    sut.synthesize(signature, rows);
}

TEST_F(DefaultEnumeratingSynthesizerTest, TheFirstBankedTermThatGivesEveryOutputIsWrittenAndNamedEnumerated) {
    bank = {make_banked("identity", &int_type, {1, 2, 5}), make_banked("inc", &int_type, {2, 3, 6}),
            make_banked("succ", &int_type, {2, 3, 6})};
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("enumerated", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "inc");
}

TEST_F(DefaultEnumeratingSynthesizerTest, ATermThatMissesOneRowIsSkipped) {
    bank = {make_banked("almost", &int_type, {2, 3, 7}), make_banked("inc", &int_type, {2, 3, 6})};
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "inc");
}

TEST_F(DefaultEnumeratingSynthesizerTest, ATermOfAnotherTypeIsSkipped) {
    bank = {make_banked("other", &bool_type, {2, 3, 6}), make_banked("inc", &int_type, {2, 3, 6})};
    EXPECT_EQ(sut.synthesize(signature, rows), made);
    EXPECT_EQ(handed, "inc");
}

TEST_F(DefaultEnumeratingSynthesizerTest, ValuesAreComparedUnderTheReturnType) {
    bank = {make_banked("inc", &int_type, {2, 3, 6})};
    EXPECT_CALL(compare_values, compare_values(&int_type, _, _)).Times(3).WillRepeatedly(Return(true));
    sut.synthesize(signature, rows);
}

TEST_F(DefaultEnumeratingSynthesizerTest, NoTermThatGivesTheOutputsGivesNothing) {
    bank = {make_banked("identity", &int_type, {1, 2, 5})};
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, rows), nullptr);
}
