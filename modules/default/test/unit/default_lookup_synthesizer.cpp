#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "synthesizers/default_lookup_synthesizer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Return;

struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};
struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};
struct MockMakeCase {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_case,
                (const type*, size_t, const function_signature&), (const));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};

// The signature takes two ints and gives an int. Values are ints printed in decimal. A literal is a definition named
// for its value; a case is a definition named "case". Names are "arm0", "arm1", … in order. The term writer records
// each term it is handed and gives a fresh expression for it; the definition maker gives a definition with the name
// and expression it is handed.
struct DefaultLookupSynthesizerTest : public ::testing::Test {
    NiceMock<MockPrintValue> print_value;
    NiceMock<MockMakeLiteral> make_literal;
    NiceMock<MockMakeCase> make_case;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    default_lookup_synthesizer<NiceMock<MockPrintValue>, NiceMock<MockMakeLiteral>, NiceMock<MockMakeCase>,
                       NiceMock<MockMakeName>, NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>
        sut{print_value, make_literal, make_case, make_name, write_term, make_definition};

    type int_type{.content = std::type_index(typeid(int))};
    type function_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    function_signature signature{.parameter_types = {&int_type, &int_type}, .return_type = &int_type};
    std::shared_ptr<const function_definition> case_definition = std::make_shared<const function_definition>(
        function_definition{.name = "case", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::vector<term> terms;
    std::vector<std::shared_ptr<expression>> expressions;
    size_t names_made;

    void SetUp() override {
        names_made = 0;
        ON_CALL(print_value, print_value(_, _)).WillByDefault([](const type*, const std::any& value) {
            return std::to_string(std::any_cast<int>(value));
        });
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([](const type* value_type, std::any value) {
            return std::make_shared<const function_definition>(
                function_definition{.name = std::to_string(std::any_cast<int>(value)),
                                    .function_type = value_type,
                                    .callable = {},
                                    .expression = nullptr});
        });
        ON_CALL(make_case, make_case(_, _, _)).WillByDefault(Return(case_definition));
        ON_CALL(make_name, make_name()).WillByDefault([this]() { return "arm" + std::to_string(names_made++); });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            terms.push_back(built);
            expressions.push_back(std::make_shared<expression>(
                expression{.parameter_types = {}, .root = expressions.size(), .nodes = {}}));
            return expressions.back();
        });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([](std::string name, std::shared_ptr<expression> e) {
                return std::make_shared<const function_definition>(function_definition{
                    .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = std::move(e)});
            });
    }
    static example make_row(int first, int second, int output) {
        return example{.inputs = {std::any(first), std::any(second)}, .output = std::any(output)};
    }
    // The term written for a definition the synthesizer made.
    const term& find_term(const std::shared_ptr<const function_definition>& defined) const {
        size_t index = 0;
        while (expressions.at(index) != defined->expression)
            ++index;
        return terms.at(index);
    }
    static const term::call& as_call(const term& built) { return std::get<term::call>(built.content); }
    static size_t as_param(const term& built) { return std::get<term::param>(built.content).index; }
    static const std::shared_ptr<const function_definition>& as_reference(const term& built) {
        return std::get<term::reference>(built.content).definition;
    }
};

}

TEST_F(DefaultLookupSynthesizerTest, NoRowsGiveNoLookup) {
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(signature, {}), nullptr);
}

TEST_F(DefaultLookupSynthesizerTest, AFunctionTypedOutputGivesNoLookup) {
    const function_signature gives_function{.parameter_types = {&int_type}, .return_type = &function_type};
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_EQ(sut.synthesize(gives_function, {example{.inputs = {std::any(1)}, .output = std::any(2)}}), nullptr);
}

TEST_F(DefaultLookupSynthesizerTest, RowsWithOneOutputGiveALiteralOfIt) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 2, 7), make_row(3, 4, 7)});
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(made->name, "lookup");
    const term::call& literal = as_call(find_term(made));
    EXPECT_EQ(literal.definition->name, "7");
    EXPECT_EQ(literal.definition->function_type, &int_type);
    EXPECT_TRUE(literal.children.empty());
}

TEST_F(DefaultLookupSynthesizerTest, RowsWithOneOutputMakeNoCase) {
    EXPECT_CALL(make_case, make_case(_, _, _)).Times(0);
    EXPECT_CALL(make_name, make_name()).Times(0);
    sut.synthesize(signature, {make_row(1, 2, 7), make_row(3, 4, 7)});
}

TEST_F(DefaultLookupSynthesizerTest, TheLookupIsWrittenOverTheSignaturesParameters) {
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _)).Times(3);
    sut.synthesize(signature, {make_row(1, 5, 10), make_row(2, 5, 20)});
}

TEST_F(DefaultLookupSynthesizerTest, TheRowsAreSplitOnTheInputWithTheFewestDistinctValues) {
    EXPECT_CALL(make_case, make_case(&int_type, 1, signature)).WillOnce(Return(case_definition));
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 5, 10), make_row(2, 5, 10), make_row(3, 6, 30)});
    ASSERT_NE(made, nullptr);
    const term::call& split = as_call(find_term(made));
    EXPECT_EQ(split.definition, case_definition);
    EXPECT_EQ(as_param(split.children.at(0)), 1u);
}

TEST_F(DefaultLookupSynthesizerTest, OfInputsThatSplitAlikeTheFirstIsSplitOn) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 5, 10), make_row(2, 6, 20)});
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(as_param(as_call(find_term(made)).children.at(0)), 0u);
}

TEST_F(DefaultLookupSynthesizerTest, AnInputWithOneValueIsNotSplitOn) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(4, 1, 10), make_row(4, 2, 20), make_row(4, 3, 30)});
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(as_param(as_call(find_term(made)).children.at(0)), 1u);
}

TEST_F(DefaultLookupSynthesizerTest, AFunctionTypedInputIsNeverSplitOn) {
    const function_signature takes_function{.parameter_types = {&function_type, &int_type},
                                            .return_type = &int_type};
    EXPECT_CALL(print_value, print_value(_, _)).Times(AnyNumber());
    EXPECT_CALL(print_value, print_value(&function_type, _)).Times(0);
    EXPECT_CALL(make_case, make_case(&int_type, 1, takes_function)).WillOnce(Return(case_definition));
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(takes_function, {make_row(1, 5, 10), make_row(2, 6, 20)});
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(as_param(as_call(find_term(made)).children.at(0)), 1u);
}

TEST_F(DefaultLookupSynthesizerTest, EachSmallerGroupIsAKeyLiteralAndAReferenceToItsArmThenTheDefaultThenTheArguments) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 0, 10), make_row(2, 1, 20), make_row(2, 2, 20), make_row(3, 3, 30)});
    ASSERT_NE(made, nullptr);
    const term::call& split = as_call(find_term(made));
    ASSERT_EQ(split.children.size(), 8u);
    EXPECT_EQ(as_param(split.children[0]), 0u);
    EXPECT_EQ(as_call(split.children[1]).definition->name, "1");
    EXPECT_EQ(as_call(find_term(as_reference(split.children[2]))).definition->name, "10");
    EXPECT_EQ(as_call(split.children[3]).definition->name, "3");
    EXPECT_EQ(as_call(find_term(as_reference(split.children[4]))).definition->name, "30");
    EXPECT_EQ(as_call(find_term(as_reference(split.children[5]))).definition->name, "20");
    EXPECT_EQ(as_param(split.children[6]), 0u);
    EXPECT_EQ(as_param(split.children[7]), 1u);
}

TEST_F(DefaultLookupSynthesizerTest, TheCaseIsMadeForTheKeysTypeOneKeyPerSmallerGroupAndTheSignature) {
    EXPECT_CALL(make_case, make_case(&int_type, 2, signature)).WillOnce(Return(case_definition));
    sut.synthesize(signature, {make_row(1, 0, 10), make_row(2, 1, 20), make_row(2, 2, 20), make_row(3, 3, 30)});
}

TEST_F(DefaultLookupSynthesizerTest, KeyLiteralsAreMadeOfTheKeysType) {
    type other_int_type{.content = std::type_index(typeid(int))};
    const function_signature keyed{.parameter_types = {&other_int_type}, .return_type = &int_type};
    EXPECT_CALL(make_literal, make_literal(_, _)).Times(AnyNumber());
    EXPECT_CALL(make_literal, make_literal(&other_int_type, _)).Times(::testing::AtLeast(1));
    sut.synthesize(keyed, {example{.inputs = {std::any(1)}, .output = std::any(10)},
                           example{.inputs = {std::any(2)}, .output = std::any(20)}});
}

TEST_F(DefaultLookupSynthesizerTest, ArmsAreNamedInTheOrderTheirGroupsFirstAppear) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 0, 10), make_row(2, 1, 20), make_row(2, 2, 20), make_row(3, 3, 30)});
    ASSERT_NE(made, nullptr);
    const term::call& split = as_call(find_term(made));
    EXPECT_EQ(as_reference(split.children[2])->name, "arm0");
    EXPECT_EQ(as_reference(split.children[4])->name, "arm2");
    EXPECT_EQ(as_reference(split.children[5])->name, "arm1");
}

TEST_F(DefaultLookupSynthesizerTest, OfGroupsAlikeInSizeTheFirstIsTheDefault) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 0, 10), make_row(2, 0, 20)});
    ASSERT_NE(made, nullptr);
    const term::call& split = as_call(find_term(made));
    ASSERT_EQ(split.children.size(), 6u);
    EXPECT_EQ(as_call(split.children[1]).definition->name, "2");
    EXPECT_EQ(as_call(find_term(as_reference(split.children[2]))).definition->name, "20");
    EXPECT_EQ(as_call(find_term(as_reference(split.children[3]))).definition->name, "10");
}

TEST_F(DefaultLookupSynthesizerTest, EachArmIsBuiltFromItsOwnRowsOnly) {
    const std::shared_ptr<const function_definition> made =
        sut.synthesize(signature, {make_row(1, 5, 10), make_row(2, 5, 20), make_row(3, 6, 30)});
    ASSERT_NE(made, nullptr);
    const term::call& outer = as_call(find_term(made));
    EXPECT_EQ(as_param(outer.children.at(0)), 1u);
    EXPECT_EQ(as_call(find_term(as_reference(outer.children.at(2)))).definition->name, "30");
    const term::call& inner = as_call(find_term(as_reference(outer.children.at(3))));
    EXPECT_EQ(inner.definition, case_definition);
    ASSERT_EQ(inner.children.size(), 6u);
    EXPECT_EQ(as_param(inner.children[0]), 0u);
    EXPECT_EQ(as_call(inner.children[1]).definition->name, "2");
    EXPECT_EQ(as_call(find_term(as_reference(inner.children[2]))).definition->name, "20");
    EXPECT_EQ(as_call(find_term(as_reference(inner.children[3]))).definition->name, "10");
}
