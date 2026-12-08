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
#include "rules/boolean_case_rewriter.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;

struct MockReadTerm {
    MOCK_METHOD(term, read_term, (const expression&), (const));
};
struct MockWriteTerm {
    MOCK_METHOD(std::shared_ptr<expression>, write_term, (std::vector<const type*>, const term&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(definition_t, make_definition, (std::string, std::shared_ptr<expression>), ());
};

// Signature (bool, int) → int. The cut is a whole one-key case written as a real expression:
// case(subject, key, &taken, &fallback, x0, x1). The arms' bodies are one call each, to `f_body` and `g_body`. The term
// reader reads the root of what it is handed: a param as itself, a call by its definition alone. The term writer keeps
// the term it is handed, printed by names. The choice is `if` over ints; the equalities are over ints and longs.
struct BooleanCaseRewriterTest : public ::testing::Test {
    NiceMock<MockReadTerm> read_term;
    NiceMock<MockWriteTerm> write_term;
    NiceMock<MockMakeDefinition> make_definition;

    type bool_type{.content = std::type_index(typeid(bool))};
    type int_type{.content = std::type_index(typeid(int))};
    type long_type{.content = std::type_index(typeid(long))};
    type bool_case_type{.content = function_signature{.parameter_types = {&bool_type}, .return_type = &int_type}};
    type int_case_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    type if_type{.content = function_signature{.parameter_types = {&bool_type, &int_type, &int_type},
                                               .return_type = &int_type}};
    type bool_if_type{.content = function_signature{.parameter_types = {&bool_type, &bool_type, &bool_type},
                                                    .return_type = &bool_type}};
    type equal_int_type{.content = function_signature{.parameter_types = {&int_type, &int_type},
                                                      .return_type = &bool_type}};
    type equal_long_type{.content = function_signature{.parameter_types = {&long_type, &long_type},
                                                       .return_type = &bool_type}};
    definition_t choice = make_named("if", &if_type, {}, nullptr);
    definition_t bool_choice = make_named("bool_if", &bool_if_type, {}, nullptr);
    definition_t equal_int = make_named("equal_int", &equal_int_type, {}, nullptr);
    definition_t equal_long = make_named("equal_long", &equal_long_type, {}, nullptr);
    definition_t taken = make_arm("f_body");
    definition_t fallback = make_arm("g_body");
    function_signature signature{.parameter_types = {&bool_type, &int_type}, .return_type = &int_type};
    expression model{.parameter_types = {&bool_type, &int_type}, .root = 0, .nodes = {}};
    std::shared_ptr<expression> written = std::make_shared<expression>(
        ::expression{.parameter_types = {}, .root = 0, .nodes = {}});
    definition_t made = make_named("chosen", nullptr, {}, nullptr);
    std::string handed;

    using sut_t =
        boolean_case_rewriter<NiceMock<MockReadTerm>, NiceMock<MockWriteTerm>, NiceMock<MockMakeDefinition>>;

    void SetUp() override {
        ON_CALL(read_term, read_term(_)).WillByDefault([](const expression& read) {
            const node& root = read.nodes.at(read.root);
            if (const node::param* const param = std::get_if<node::param>(&root.content))
                return term{.content = term::param{.index = param->index}};
            return term{.content = term::call{.definition = std::get<node::call>(root.content).definition,
                                              .children = {}}};
        });
        ON_CALL(write_term, write_term(_, _)).WillByDefault([this](std::vector<const type*>, const term& built) {
            handed = print_term(built);
            return written;
        });
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(made));
    }
    sut_t make_sut(std::vector<definition_t> choices, std::vector<definition_t> equals) {
        return sut_t{read_term, write_term, make_definition, &bool_type, std::move(choices), std::move(equals)};
    }
    static definition_t make_named(std::string name, const type* function_type,
                                   function_definition::callable_t callable, std::shared_ptr<expression> syntax) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = function_type, .callable = std::move(callable),
            .expression = std::move(syntax)});
    }
    // An arm whose body is one call to a definition named `body`.
    definition_t make_arm(std::string body) const {
        const definition_t called = make_named(std::move(body), nullptr, {}, nullptr);
        return make_named("arm", nullptr, {},
                          std::make_shared<expression>(::expression{
                              .parameter_types = {&bool_type, &int_type},
                              .root = 0,
                              .nodes = {{0, node{.content = node::call{.definition = called, .children = {}}}}}}));
    }
    static definition_t make_key(std::string name, std::any value) {
        return make_named(std::move(name), nullptr,
                          [value](record&, size_t&, const std::any*) { return value; }, nullptr);
    }
    // Writes case(x<subject>, key, &keyed, &other, x<arguments…>) into the model, rooted at 0.
    void make_case_model(const type* case_type, size_t subject, definition_t key, definition_t keyed,
                         definition_t other, std::vector<size_t> arguments) {
        model.nodes.clear();
        const definition_t case_definition = make_named("case", case_type, {}, nullptr);
        model.nodes.emplace(1, node{.content = node::param{.index = subject}});
        model.nodes.emplace(2, node{.content = node::call{.definition = std::move(key), .children = {}}});
        model.nodes.emplace(3, node{.content = node::reference{.definition = std::move(keyed)}});
        model.nodes.emplace(4, node{.content = node::reference{.definition = std::move(other)}});
        std::vector<node_id> children{1, 2, 3, 4};
        node_id next = 5;
        for (const size_t argument : arguments) {
            model.nodes.emplace(next, node{.content = node::param{.index = argument}});
            children.push_back(next++);
        }
        model.nodes.emplace(0, node{.content = node::call{.definition = case_definition, .children = children}});
    }
    traced_cut make_traced() {
        return traced_cut{.cut = cut{.expression = &model, .root = 0, .frontier = {}},
                          .region = cut_region{.interior = {0}, .edges = {}, .reads_arguments = true},
                          .signature = signature,
                          .rows = {}};
    }
    static std::string print_term(const term& printed) {
        if (const term::param* const param = std::get_if<term::param>(&printed.content))
            return "x" + std::to_string(param->index);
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

TEST_F(BooleanCaseRewriterTest, ACaseOnTrueIsAnIfWithTheArmsBodiesInPlace) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken, fallback, {0, 1});
    const sut_t sut = make_sut({choice}, {});
    EXPECT_CALL(write_term, write_term(signature.parameter_types, _));
    EXPECT_CALL(make_definition, make_definition("chosen", written)).WillOnce(Return(made));
    EXPECT_EQ(sut.rewrite_cut(make_traced()), (std::vector<definition_t>{made}));
    EXPECT_EQ(handed, "if(x0,f_body,g_body)");
}

TEST_F(BooleanCaseRewriterTest, ACaseOnFalseSwapsTheBranches) {
    make_case_model(&bool_case_type, 0, make_key("false", std::any(false)), taken, fallback, {0, 1});
    const sut_t sut = make_sut({choice}, {});
    EXPECT_EQ(sut.rewrite_cut(make_traced()).size(), 1u);
    EXPECT_EQ(handed, "if(x0,g_body,f_body)");
}

TEST_F(BooleanCaseRewriterTest, AKeyOfAnotherTypeIsTestedByThatTypesEquality) {
    make_case_model(&int_case_type, 1, make_key("5", std::any(5)), taken, fallback, {0, 1});
    const sut_t sut = make_sut({choice}, {equal_long, equal_int});
    EXPECT_EQ(sut.rewrite_cut(make_traced()).size(), 1u);
    EXPECT_EQ(handed, "if(equal_int(x1,5),f_body,g_body)");
}

TEST_F(BooleanCaseRewriterTest, AKeyOfATypeWithNoEqualityGivesNothing) {
    make_case_model(&int_case_type, 1, make_key("5", std::any(5)), taken, fallback, {0, 1});
    const sut_t sut = make_sut({choice}, {equal_long});
    EXPECT_TRUE(sut.rewrite_cut(make_traced()).empty());
}

TEST_F(BooleanCaseRewriterTest, TheChoiceOfTheCutsReturnTypeIsUsed) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken, fallback, {0, 1});
    const sut_t sut = make_sut({choice, bool_choice}, {});
    sut.rewrite_cut(make_traced());
    EXPECT_EQ(handed, "if(x0,f_body,g_body)");
}

TEST_F(BooleanCaseRewriterTest, NoChoiceOfTheCutsReturnTypeGivesNothing) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken, fallback, {0, 1});
    const sut_t sut = make_sut({bool_choice}, {});
    EXPECT_TRUE(sut.rewrite_cut(make_traced()).empty());
}

TEST_F(BooleanCaseRewriterTest, ArmsThatDoNotTakeTheParamsInOrderGiveNothing) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken, fallback, {1, 0});
    const sut_t sut = make_sut({choice}, {});
    EXPECT_TRUE(sut.rewrite_cut(make_traced()).empty());
}

TEST_F(BooleanCaseRewriterTest, AnArmWithNoBodyGivesNothing) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken,
                    make_named("primitive", nullptr, {}, nullptr), {0, 1});
    const sut_t sut = make_sut({choice}, {});
    EXPECT_TRUE(sut.rewrite_cut(make_traced()).empty());
}

TEST_F(BooleanCaseRewriterTest, ACaseWithChildrenBeyondOneKeyAndTheParamsGivesNothing) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken, fallback, {0, 1, 1});
    const sut_t sut = make_sut({choice}, {});
    EXPECT_TRUE(sut.rewrite_cut(make_traced()).empty());
}

TEST_F(BooleanCaseRewriterTest, ACutWithAFrontierGivesNothing) {
    make_case_model(&bool_case_type, 0, make_key("true", std::any(true)), taken, fallback, {0, 1});
    traced_cut traced = make_traced();
    traced.cut.frontier = {3};
    const sut_t sut = make_sut({choice}, {});
    EXPECT_TRUE(sut.rewrite_cut(traced).empty());
}

TEST_F(BooleanCaseRewriterTest, ACutRootedAtAnythingButACaseGivesNothing) {
    model.nodes.emplace(0, node{.content = node::call{.definition = make_named("other", &bool_case_type, {}, nullptr),
                                                      .children = {}}});
    const sut_t sut = make_sut({choice}, {});
    EXPECT_TRUE(sut.rewrite_cut(make_traced()).empty());
}
