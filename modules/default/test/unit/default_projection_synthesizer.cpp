#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/default_projection_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};

// The signature takes a bool and two ints and gives an int. Values are ints compared by value; the comparer is never
// handed a bool unless the synthesizer compares a parameter of another type than the return type. The term writer
// records every term and gives `written`; the definition maker gives `made`.
struct DefaultProjectionSynthesizerTest : public ::testing::Test {
    NiceMock<MockCompareValues> compare_values;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    default_projection_synthesizer<NiceMock<MockCompareValues>, NiceMock<MockWriteTerm>,
                                   NiceMock<MockMakeDefinition>> sut{
        compare_values, write_term, make_definition};

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    function_signature signature{.parameter_types = {&bool_type, &int_type, &int_type}, .return_type = &int_type};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        expression{.parameter_types = {}, .root = 1, .nodes = {}});
    std::shared_ptr<const function_definition> made = std::make_shared<const function_definition>(
        function_definition{.name = "projection", .function_type = nullptr, .callable = {}, .expression = written});
    std::vector<term> terms;

    void SetUp() override {
        ON_CALL(compare_values, compare_values(_, _, _))
            .WillByDefault([](const type*, const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            terms.push_back(built);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    static example make_row(int first, int second, int output) {
        return example{.inputs = {std::any(true), std::any(first), std::any(second)}, .output = std::any(output)};
    }
    size_t projected_index() const {
        const term::param* const param = std::get_if<term::param>(&terms.at(0).content);
        return param == nullptr ? 99 : param->index;
    }
};

}

TEST_F(DefaultProjectionSynthesizerTest, NoRowsGiveNoProjection) {
    EXPECT_CALL(write_term, write_term(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(DefaultProjectionSynthesizerTest, AnInputEqualToTheOutputInEveryRowIsProjected) {
    EXPECT_EQ(sut.synthesize(signature, {make_row(1, 5, 5), make_row(2, 6, 6)}), made);
    ASSERT_EQ(terms.size(), 1u);
    EXPECT_EQ(projected_index(), 2u);
}

TEST_F(DefaultProjectionSynthesizerTest, TheFirstAgreeingInputIsProjected) {
    sut.synthesize(signature, {make_row(5, 5, 5), make_row(6, 6, 6)});
    ASSERT_EQ(terms.size(), 1u);
    EXPECT_EQ(projected_index(), 1u);
}

TEST_F(DefaultProjectionSynthesizerTest, AnInputThatDisagreesInOneRowIsNotProjected) {
    sut.synthesize(signature, {make_row(5, 5, 5), make_row(7, 6, 6)});
    ASSERT_EQ(terms.size(), 1u);
    EXPECT_EQ(projected_index(), 2u);
}

TEST_F(DefaultProjectionSynthesizerTest, AnInputOfAnotherTypeThanTheOutputIsNeverCompared) {
    EXPECT_CALL(compare_values, compare_values(&int_type, _, _)).Times(::testing::AtLeast(1));
    EXPECT_CALL(compare_values, compare_values(&bool_type, _, _)).Times(0);
    sut.synthesize(signature, {make_row(1, 2, 3), make_row(4, 5, 6)});
}

TEST_F(DefaultProjectionSynthesizerTest, NoAgreeingInputGivesNoProjection) {
    EXPECT_CALL(write_term, write_term(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {make_row(1, 2, 3), make_row(4, 5, 6)}), nullptr);
}

TEST_F(DefaultProjectionSynthesizerTest, TheProjectionIsWrittenOverTheSignaturesParametersAndNamedProjection) {
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition("projection", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.synthesize(signature, {make_row(1, 5, 5)}), made);
}
