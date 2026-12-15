#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/random_cut_maker.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::StrictMock;

struct MockFindExpressions {
    MOCK_METHOD(std::vector<expression*>, find_expressions, (expression&, const std::vector<node_id>&), (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The model is f(g(x0, x1), x0): node 1 calls f on 2 and 3, node 2 calls g on 4 and 5, and 3, 4 and 5 are params.
// Its helper is g(x0, x0): node 10 calls g on the params 11 and 12. Every node, in order, with its subtree's size as its
// weight capped at 4: 1 (4), 2 (3), 3, 4, 5 (1 each), 10 (3), 11, 12 (1 each), 15 in all, so a root draw below 4 is node
// 1, 4 to 6 node 2, 7 node 3, 8 node 4, 9 node 5, 10 to 12 node 10, 13 node 11 and 14 node 12. A whole subtree is taken
// below 100 thousandths and a child below 500, at most 6 levels deep: a draw of 0 takes the whole subtree, 200 takes a
// child, 999 takes neither.
struct RandomCutMakerTest : public ::testing::Test {
    NiceMock<MockFindExpressions> find_expressions;
    NiceMock<MockDraw> draw;
    random_cut_maker<NiceMock<MockFindExpressions>, NiceMock<MockDraw>> sut{find_expressions, draw, 4, 100, 500, 6};

    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 2,
                     .roots = {1},
                     .nodes = {{1, node{.content = node::call{.definition = f, .children = {2, 3}}}},
                               {2, node{.content = node::call{.definition = g, .children = {4, 5}}}},
                               {3, node{.content = node::param{.index = 0}}},
                               {4, node{.content = node::param{.index = 0}}},
                               {5, node{.content = node::param{.index = 1}}}}};
    expression helper{.parameter_count = 1,
                      .roots = {10},
                      .nodes = {{10, node{.content = node::call{.definition = g, .children = {11, 12}}}},
                                {11, node{.content = node::param{.index = 0}}},
                                {12, node{.content = node::param{.index = 0}}}}};

    void SetUp() override {
        ON_CALL(find_expressions, find_expressions(_, _))
            .WillByDefault(Return(std::vector<expression*>{&model, &helper}));
        ON_CALL(draw, draw(_)).WillByDefault(Return(999));
    }
};

}

TEST_F(RandomCutMakerTest, AModelWithNoNodesGivesNoCut) {
    expression empty{.parameter_count = 0, .roots = {}, .nodes = {}};
    EXPECT_CALL(find_expressions, find_expressions(Ref(empty), std::vector<node_id>{}))
        .WillOnce(Return(std::vector<expression*>{&empty}));
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_FALSE(sut.make_cut(empty).has_value());
}

TEST_F(RandomCutMakerTest, ALeafDrawnRootsACutOfItselfAfterOneWholeSubtreeChance) {
    StrictMock<MockDraw> strict_draw;
    random_cut_maker<NiceMock<MockFindExpressions>, StrictMock<MockDraw>> strict_sut{find_expressions, strict_draw,
                                                                                     4, 100, 500, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(15)).WillOnce(Return(7));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 3, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, TheRootIsDrawnAmongEveryExpressionsNodes) {
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), std::vector<node_id>{}))
        .WillOnce(Return(std::vector<expression*>{&model, &helper}));
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(10));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &helper, .root = 10, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, ANodeDrawnInTheModelRootsTheCutInTheModel) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(4));
    EXPECT_CALL(draw, draw(1000)).Times(3).WillRepeatedly(Return(999));
    const std::optional<cut> made = sut.make_cut(model);
    ASSERT_TRUE(made.has_value());
    EXPECT_EQ(made.value().expression, &model);
    EXPECT_EQ(made.value().root, 2u);
}

TEST_F(RandomCutMakerTest, AWholeSubtreeDrawnAtTheRootSeversNothing) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, EveryChildNotTakenIsSeveredInOrder) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).Times(3).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}

TEST_F(RandomCutMakerTest, ATakenChildGrowsAndItsSeveredChildrenComeFirstDepthFirst) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000))
        .WillOnce(Return(999))
        .WillOnce(Return(200))
        .WillOnce(Return(999))
        .WillOnce(Return(999))
        .WillOnce(Return(999))
        .WillOnce(Return(999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, AWholeSubtreeTakenBelowTheRootSeversNothingUnderIt) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999)).WillOnce(Return(200)).WillOnce(Return(0)).WillOnce(Return(999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {3}}));
}

TEST_F(RandomCutMakerTest, AChildAsDeepAsTheLimitIsSeveredWithoutADraw) {
    // At most 2 levels: node 2, one level down, takes no child; its children 4 and 5 are severed undrawn.
    StrictMock<MockDraw> strict_draw;
    random_cut_maker<NiceMock<MockFindExpressions>, StrictMock<MockDraw>> strict_sut{find_expressions, strict_draw,
                                                                                     4, 100, 500, 2};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(200));  // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 2: not whole; 4 and 5 too deep
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // child 3: severed
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, AWholeSubtreeIsTakenWhateverTheDepthLimit) {
    random_cut_maker<NiceMock<MockFindExpressions>, NiceMock<MockDraw>> shallow_sut{find_expressions, draw, 4,
                                                                                    100, 500, 1};
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(shallow_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, TheDrawsAreTheRootThenTheWholeSubtreeChanceBeforeEachNodesChildrenInOrder) {
    StrictMock<MockDraw> strict_draw;
    random_cut_maker<NiceMock<MockFindExpressions>, StrictMock<MockDraw>> strict_sut{find_expressions, strict_draw,
                                                                                     4, 100, 500, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(200));  // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 2: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(200));  // child 4: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 4: not whole, a param
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // child 5: severed
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // child 3: severed
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {5, 3}}));
}

TEST_F(RandomCutMakerTest, AChanceAtTheThresholdIsNotTaken) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(100)).WillOnce(Return(500)).WillOnce(Return(500));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}

TEST_F(RandomCutMakerTest, ARootsChanceGrowsWithItsSubtree) {
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(6)).WillOnce(Return(7));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 2u);
    EXPECT_EQ(sut.make_cut(model).value().root, 3u);
}

TEST_F(RandomCutMakerTest, ARootsChanceStopsGrowingAtTheCap) {
    // Node 1's subtree has 5 nodes but weighs 4: a draw of 4 is already node 2.
    EXPECT_CALL(draw, draw(15)).WillOnce(Return(3)).WillOnce(Return(4));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 1u);
    EXPECT_EQ(sut.make_cut(model).value().root, 2u);
}
