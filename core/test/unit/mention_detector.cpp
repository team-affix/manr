#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/mention_detector.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetBody {
    MOCK_METHOD(body*, get, (const function_definition*), (const));
};

// Definitions a, b, c and a primitive; each test wires what their bodies mention.
struct MentionDetectorTest : public ::testing::Test {
    NiceMock<MockGetBody> get_body;
    mention_detector<NiceMock<MockGetBody>> sut{get_body};

    std::shared_ptr<const function_definition> a = make_definition("a");
    std::shared_ptr<const function_definition> b = make_definition("b");
    std::shared_ptr<const function_definition> c = make_definition("c");
    std::shared_ptr<const function_definition> primitive = make_definition("primitive");
    body a_body{{}};
    body b_body{{}};
    body c_body{{}};
    body target{{}};

    std::shared_ptr<const function_definition> make_definition(const char* name) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}});
    }
    void SetUp() override {
        ON_CALL(get_body, get(_)).WillByDefault(Return(nullptr));
        ON_CALL(get_body, get(a.get())).WillByDefault(Return(&a_body));
        ON_CALL(get_body, get(b.get())).WillByDefault(Return(&b_body));
        ON_CALL(get_body, get(c.get())).WillByDefault(Return(&c_body));
    }
};

}

TEST_F(MentionDetectorTest, APrimitiveReachesNothing) {
    EXPECT_FALSE(sut.detect_mention(*primitive, &target));
}

TEST_F(MentionDetectorTest, ADefinitionReachesItsOwnBody) {
    EXPECT_TRUE(sut.detect_mention(*a, &a_body));
}

TEST_F(MentionDetectorTest, ABodyThatMentionsOnlyPrimitivesReachesNoOtherBody) {
    a_body.insert_node(1, node{.content = node::call{.definition = primitive, .children = {}}});
    EXPECT_FALSE(sut.detect_mention(*a, &target));
}

TEST_F(MentionDetectorTest, ACallReachesItsCalleesBody) {
    a_body.insert_node(1, node{.content = node::call{.definition = b, .children = {}}});
    EXPECT_TRUE(sut.detect_mention(*a, &b_body));
}

TEST_F(MentionDetectorTest, AReferenceReachesItsDefinitionsBody) {
    a_body.insert_node(1, node{.content = node::reference{.definition = b}});
    EXPECT_TRUE(sut.detect_mention(*a, &b_body));
}

TEST_F(MentionDetectorTest, ReachingGoesThroughSeveralBodies) {
    a_body.insert_node(1, node{.content = node::param{.index = 0}});
    a_body.insert_node(2, node{.content = node::call{.definition = b, .children = {1}}});
    b_body.insert_node(3, node{.content = node::reference{.definition = c}});
    EXPECT_TRUE(sut.detect_mention(*a, &c_body));
    EXPECT_FALSE(sut.detect_mention(*c, &a_body));
}

TEST_F(MentionDetectorTest, ABodyMentionedManyTimesIsVisitedOnce) {
    a_body.insert_node(1, node{.content = node::call{.definition = b, .children = {}}});
    a_body.insert_node(2, node{.content = node::call{.definition = b, .children = {}}});
    a_body.insert_node(3, node{.content = node::reference{.definition = b}});
    EXPECT_CALL(get_body, get(a.get())).WillOnce(Return(&a_body));
    EXPECT_CALL(get_body, get(b.get())).WillOnce(Return(&b_body));
    EXPECT_FALSE(sut.detect_mention(*a, &target));
}
