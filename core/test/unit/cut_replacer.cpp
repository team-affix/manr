#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_position_pool.hpp"
#include "infrastructure/cut_replacer.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Return;

namespace {

struct MockGetBodyRoot {
    MOCK_METHOD(const node*, get, (context_id), (const));
};

struct MockFindInputs {
    MOCK_METHOD(cut_inputs, find_inputs, (const cut&));
};

struct MockLocateNode {
    MOCK_METHOD(const node*, locate, (const node*, const std::shared_ptr<const node_position>&), (const));
};

struct MockInternNode {
    MOCK_METHOD(const node*, intern, (node));
};

struct MockSubstitute {
    MOCK_METHOD(const node*, substitute, (const node*, const std::vector<const node*>&));
};

struct MockReplace {
    MOCK_METHOD(const node*, replace, (const node*, const std::shared_ptr<const node_position>&, const node*));
};

struct MockSetBodyRoot {
    MOCK_METHOD(void, set, (context_id, const node*));
};

struct CutReplacerTest : public ::testing::Test {
    node_position_pool positions;
    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }
    MockGetBodyRoot get_body_root;
    MockFindInputs find_inputs;
    MockLocateNode locate_node;
    MockInternNode intern_node;
    MockSubstitute substitute;
    MockReplace replace;
    MockSetBodyRoot set_body_root;
    cut_replacer<MockGetBodyRoot, MockFindInputs, MockLocateNode, MockInternNode, MockSubstitute, MockReplace,
                 MockSetBodyRoot> sut{get_body_root, find_inputs, locate_node, intern_node, substitute, replace,
                                      set_body_root};

    function_definition model{
        .name = "model",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = context_id{3},
    };
    node edge{.content = node::param{.index = 51}};
    node root{.content = node::param{.index = 52}};
    node candidate{.content = node::param{.index = 53}};
    node placed{.content = node::param{.index = 54}};
    node new_root{.content = node::param{.index = 55}};
    node p0{.content = node::param{.index = 0}};
    node p1{.content = node::param{.index = 1}};
    std::shared_ptr<const node_position> at_root = at({0});
    std::shared_ptr<const node_position> at_edge = at({0, 1});
    cut target{.body = &model, .root = at_root, .frontier = {at_edge}};
};

}

TEST_F(CutReplacerTest, TheCandidateIsPlacedOverTheEdgesAtTheCutsRootAndTheBodysRootIsSet) {
    EXPECT_CALL(intern_node, intern(_)).Times(0);
    InSequence in_order;
    EXPECT_CALL(get_body_root, get(3)).WillOnce(Return(&root));
    EXPECT_CALL(find_inputs, find_inputs(target))
        .WillOnce(Return(cut_inputs{.edges = {at_edge}, .reads_arguments = false}));
    EXPECT_CALL(locate_node, locate(&root, at_edge)).WillOnce(Return(&edge));
    EXPECT_CALL(substitute, substitute(&candidate, std::vector<const node*>{&edge})).WillOnce(Return(&placed));
    EXPECT_CALL(replace, replace(&root, at_root, &placed)).WillOnce(Return(&new_root));
    EXPECT_CALL(set_body_root, set(3, &new_root));
    sut.replace_cut(target, &candidate);
}

TEST_F(CutReplacerTest, ACutThatReadsArgumentsOffersEveryParamOfTheBodyAfterItsEdges) {
    EXPECT_CALL(get_body_root, get(3)).WillOnce(Return(&root));
    EXPECT_CALL(find_inputs, find_inputs(target))
        .WillOnce(Return(cut_inputs{.edges = {at_edge}, .reads_arguments = true}));
    EXPECT_CALL(locate_node, locate(&root, at_edge)).WillOnce(Return(&edge));
    EXPECT_CALL(intern_node, intern(node{.content = node::param{.index = 0}})).WillOnce(Return(&p0));
    EXPECT_CALL(intern_node, intern(node{.content = node::param{.index = 1}})).WillOnce(Return(&p1));
    EXPECT_CALL(substitute, substitute(&candidate, std::vector<const node*>{&edge, &p0, &p1}))
        .WillOnce(Return(&placed));
    EXPECT_CALL(replace, replace(&root, at_root, &placed)).WillOnce(Return(&new_root));
    EXPECT_CALL(set_body_root, set(3, &new_root));
    sut.replace_cut(target, &candidate);
}
