#include <any>
#include <memory>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/body_definition_maker.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::Ref;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockEvaluate {
    MOCK_METHOD(owned_t, evaluate, (const std::shared_ptr<const body>&, std::vector<std::any>, size_t&));
};
struct MockFindType {
    MOCK_METHOD(const type*, find_type, (const body&, node_id));
};
struct MockInternType {
    MOCK_METHOD(const type*, intern, (type));
};
struct MockInsertBody {
    MOCK_METHOD(void, insert, (const function_definition*, body*));
};
struct MockEraseBody {
    MOCK_METHOD(void, erase, (const function_definition*));
};

// The registry only builds the invocation the evaluator mock hands out.
struct BodyDefinitionMakerTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockEvaluate> evaluate;
    NiceMock<MockFindType> find_type;
    NiceMock<MockInternType> intern_type;
    NiceMock<MockInsertBody> insert_body;
    NiceMock<MockEraseBody> erase_body;
    body_definition_maker<NiceMock<MockEvaluate>, NiceMock<MockFindType>, NiceMock<MockInternType>,
                          NiceMock<MockInsertBody>, NiceMock<MockEraseBody>>
        sut{evaluate, find_type, intern_type, insert_body, erase_body};

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type interned{.content = std::type_index(typeid(char))};
    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{&int_type});

    void SetUp() override {
        syntax->insert_node(4, node{.content = node::param{.index = 0}});
        syntax->set_root(4);
        ON_CALL(find_type, find_type(Ref(*syntax), 4)).WillByDefault(Return(&bool_type));
        ON_CALL(intern_type, intern(_)).WillByDefault(Return(&interned));
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([this](const std::shared_ptr<const body>& callee, std::vector<std::any> values, size_t&) {
                owned_t made = registry.make_invocation(callee, std::move(values));
                made->place_record(4, record{.output = 42, .steps = 0, .subcalls = {}});
                return made;
            });
    }
};

}

TEST_F(BodyDefinitionMakerTest, TheTypeIsTheBodysParametersAndTheTypeOfItsRootInterned) {
    const type expected{.content = function_signature{.parameter_types = {&int_type}, .return_type = &bool_type}};
    EXPECT_CALL(intern_type, intern(expected)).WillOnce(Return(&interned));
    const std::shared_ptr<const function_definition> made = sut.make_body_definition("f", syntax);
    EXPECT_EQ(made->function_type, &interned);
    EXPECT_EQ(made->name, "f");
}

TEST_F(BodyDefinitionMakerTest, TheDefinitionEntersTheBodyTable) {
    const function_definition* inserted = nullptr;
    EXPECT_CALL(insert_body, insert(_, syntax.get())).WillOnce(::testing::SaveArg<0>(&inserted));
    const std::shared_ptr<const function_definition> made = sut.make_body_definition("f", syntax);
    EXPECT_EQ(inserted, made.get());
}

TEST_F(BodyDefinitionMakerTest, TheDefinitionLeavesTheBodyTableWhenItsLastHolderGoes) {
    std::shared_ptr<const function_definition> made = sut.make_body_definition("f", syntax);
    EXPECT_CALL(erase_body, erase(made.get())).Times(1);
    made.reset();
}

TEST_F(BodyDefinitionMakerTest, CallingTheDefinitionEvaluatesTheBodyAndChargesOneStep) {
    const std::shared_ptr<const function_definition> made = sut.make_body_definition("f", syntax);
    record owner{.output = {}, .steps = 0, .subcalls = {}};
    const std::any argument = 5;
    size_t remaining_steps = 10;
    EXPECT_EQ(std::any_cast<int>(made->callable(owner, remaining_steps, &argument)), 42);
    EXPECT_EQ(remaining_steps, 9u);
    EXPECT_EQ(owner.subcalls.size(), 1u);
}

TEST_F(BodyDefinitionMakerTest, CallingTheDefinitionWithNoStepLeftThrowsBeforeEvaluating) {
    const std::shared_ptr<const function_definition> made = sut.make_body_definition("f", syntax);
    record owner{.output = {}, .steps = 0, .subcalls = {}};
    const std::any argument = 5;
    size_t remaining_steps = 0;
    EXPECT_CALL(evaluate, evaluate(_, _, _)).Times(0);
    EXPECT_THROW(made->callable(owner, remaining_steps, &argument), evaluation_failure);
}

TEST_F(BodyDefinitionMakerTest, TheDefinitionKeepsItsBodyAlive) {
    const std::weak_ptr<body> watched = syntax;
    std::shared_ptr<const function_definition> made = sut.make_body_definition("f", std::move(syntax));
    EXPECT_FALSE(watched.expired());
    made.reset();
    EXPECT_TRUE(watched.expired());
}
