#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_replacer.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Return;

namespace {

struct MockFindInputs {
    MOCK_METHOD(cut_inputs, find_inputs, (const cut&));
};

struct MockInternNode {
    MOCK_METHOD(const node*, intern, (node));
};

struct MockSubstitute {
    MOCK_METHOD(const node*, substitute, (const node*, const std::vector<const node*>&));
};

struct MockReplace {
    MOCK_METHOD(const node*, replace, (const node*, const node*, const node*));
};

struct MockGetBodyRoot {
    MOCK_METHOD(const node*, get, (body_id), (const));
};

struct MockSetBodyRoot {
    MOCK_METHOD(void, set, (body_id, const node*));
};

struct CutReplacerTest : public ::testing::Test {
    MockFindInputs find_inputs;
    MockInternNode intern_node;
    MockSubstitute substitute;
    MockReplace replace;
    MockGetBodyRoot get_body_root;
    MockSetBodyRoot set_body_root;
    cut_replacer<MockFindInputs, MockInternNode, MockSubstitute, MockReplace, MockGetBodyRoot, MockSetBodyRoot> sut{
        find_inputs, intern_node, substitute, replace, get_body_root, set_body_root};

    function_definition model{
        .name = "model",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = body_id{3},
    };
    node top{.content = node::param{.index = 50}};
    node edge{.content = node::param{.index = 51}};
    node root{.content = node::param{.index = 52}};
    node candidate{.content = node::param{.index = 53}};
    node placed{.content = node::param{.index = 54}};
    node new_root{.content = node::param{.index = 55}};
    node p0{.content = node::param{.index = 0}};
    node p1{.content = node::param{.index = 1}};
    cut target{.body = &model, .top = &top, .frontier = {&edge}};
};

}

TEST_F(CutReplacerTest, TheCandidateIsPlacedOverTheEdgesAndTheBodysRootIsSet) {
    EXPECT_CALL(find_inputs, find_inputs(target))
        .WillOnce(Return(cut_inputs{.edges = {&edge}, .reads_arguments = false}));
    EXPECT_CALL(intern_node, intern(_)).Times(0);
    {
        InSequence in_order;
        EXPECT_CALL(substitute, substitute(&candidate, std::vector<const node*>{&edge})).WillOnce(Return(&placed));
        EXPECT_CALL(get_body_root, get(3)).WillOnce(Return(&root));
        EXPECT_CALL(replace, replace(&root, &top, &placed)).WillOnce(Return(&new_root));
        EXPECT_CALL(set_body_root, set(3, &new_root));
    }
    sut.replace_cut(target, &candidate);
}

TEST_F(CutReplacerTest, ACutThatReadsArgumentsOffersEveryParamOfTheBodyAfterItsEdges) {
    EXPECT_CALL(find_inputs, find_inputs(target))
        .WillOnce(Return(cut_inputs{.edges = {&edge}, .reads_arguments = true}));
    EXPECT_CALL(intern_node, intern(node{.content = node::param{.index = 0}})).WillOnce(Return(&p0));
    EXPECT_CALL(intern_node, intern(node{.content = node::param{.index = 1}})).WillOnce(Return(&p1));
    EXPECT_CALL(substitute, substitute(&candidate, std::vector<const node*>{&edge, &p0, &p1}))
        .WillOnce(Return(&placed));
    EXPECT_CALL(get_body_root, get(3)).WillOnce(Return(&root));
    EXPECT_CALL(replace, replace(&root, &top, &placed)).WillOnce(Return(&new_root));
    EXPECT_CALL(set_body_root, set(3, &new_root));
    sut.replace_cut(target, &candidate);
}
