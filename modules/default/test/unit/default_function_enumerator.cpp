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
#include "infrastructure/default_function_enumerator.hpp"
#include "value_objects/expression.hpp"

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
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>),
                ());
};

// Functions of int × int → int, probed on the ints 1 and 2 and the bools true and false. The bank holds, in order,
// `x0` (an int), `less(x0, x1)` (a bool), `add(x0, x1)` (the referenced `add` on the params in order) and
// `add(x1, x0)`. The term writer prints what it is handed; a made definition is named as asked.
struct DefaultFunctionEnumeratorTest : public ::testing::Test {
    NiceMock<MockEnumerateTerms> enumerate_terms;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;
    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type list_type{.content = std::type_index(typeid(std::string))};
    type binary_type{
        .content = function_signature{.parameter_types = {&int_type, &int_type}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> add = make_named("add");
    std::shared_ptr<const function_definition> less = make_named("less");
    bank_t bank{make_banked(term{.content = term::param{.index = 0}}, &int_type),
                make_banked(make_call(less, 0, 1), &bool_type), make_banked(make_call(add, 0, 1), &int_type),
                make_banked(make_call(add, 1, 0), &int_type)};
    std::vector<std::string> written;

    void SetUp() override {
        ON_CALL(enumerate_terms, enumerate_terms(_, _))
            .WillByDefault([this] { return std::make_shared<const bank_t>(bank); });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            written.push_back(print_term(built));
            return std::make_shared<expression>(::expression{.parameter_types = {}, .root = 0, .nodes = {}});
        });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([](std::string name, std::shared_ptr<expression>) { return make_named(std::move(name)); });
    }
    default_function_enumerator<NiceMock<MockEnumerateTerms>, NiceMock<MockWriteTerm>,
                                NiceMock<MockMakeDefinition>> make_sut(
        size_t max_functions) {
        return {enumerate_terms,
                write_term,
                make_definition,
                std::map<const type*, std::vector<std::any>>{{&int_type, {std::any(1), std::any(2)}},
                                                             {&bool_type, {std::any(true), std::any(false)}}},
                {add},
                max_functions};
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static term make_call(std::shared_ptr<const function_definition> called, size_t first, size_t second) {
        return term{.content = term::call{.definition = std::move(called),
                                          .children = {term{.content = term::param{.index = first}},
                                                       term{.content = term::param{.index = second}}}}};
    }
    static default_banked_term make_banked(term built, const type* value_type) {
        return default_banked_term{.built = std::move(built), .value_type = value_type, .values = {}, .size = 1};
    }
    static std::string print_term(const term& printed) {
        if (const term::param* const param = std::get_if<term::param>(&printed.content))
            return "x" + std::to_string(param->index);
        const term::call& call = std::get<term::call>(printed.content);
        std::string text = call.definition->name + "(";
        for (size_t index = 0; index < call.children.size(); ++index)
            text += (index == 0 ? "" : ",") + print_term(call.children[index]);
        return text + ")";
    }
};

}

TEST_F(DefaultFunctionEnumeratorTest, TermsAreEnumeratedOnEveryCombinationOfTheProbeValues) {
    EXPECT_CALL(enumerate_terms, enumerate_terms(std::vector<const type*>{&int_type, &int_type}, _))
        .WillOnce([this](const std::vector<const type*>&, const inputs_t& rows) -> shared_bank_t {
            EXPECT_EQ(rows.size(), 4u);
            EXPECT_EQ(std::any_cast<int>(rows[1][0]), 1);
            EXPECT_EQ(std::any_cast<int>(rows[1][1]), 2);
            EXPECT_EQ(std::any_cast<int>(rows[2][0]), 2);
            return std::make_shared<const bank_t>(bank);
        });
    make_sut(10).enumerate_functions({&binary_type});
}

TEST_F(DefaultFunctionEnumeratorTest, TheReferencedComeFirstThenTermsOfTheReturnTypeButNotAReferencedCallOnTheParams) {
    const auto functions = make_sut(10).enumerate_functions({&binary_type});
    ASSERT_EQ(functions.size(), 3u);
    EXPECT_EQ(functions[0], add);
    EXPECT_EQ(functions[1]->name, "fn");
    EXPECT_EQ(written, (std::vector<std::string>{"x0", "add(x1,x0)"}));
}

TEST_F(DefaultFunctionEnumeratorTest, NoMoreThanTheMaxFunctionsAreMadeForEachType) {
    EXPECT_EQ(make_sut(1).enumerate_functions({&binary_type, &binary_type}).size(), 3u);
}

TEST_F(DefaultFunctionEnumeratorTest, AParameterTypeWithNoProbesGivesNoFunctionsOfItsType) {
    const type text_binary{
        .content = function_signature{.parameter_types = {&list_type, &int_type}, .return_type = &int_type}};
    EXPECT_CALL(enumerate_terms, enumerate_terms(_, _)).Times(0);
    EXPECT_EQ(make_sut(10).enumerate_functions({&text_binary}).size(), 1u);
}
