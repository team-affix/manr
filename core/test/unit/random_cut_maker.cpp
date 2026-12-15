#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/random_cut_maker.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetNode {
    MOCK_METHOD((std::pair<expression*, node_id>), get_node, (size_t), (const));
};
struct MockGetHeat {
    MOCK_METHOD(size_t, get_heat, (node_id), (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using cut_maker_t =
    random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>, NiceMock<MockDraw>>;
using strict_cut_maker_t =
    random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>, StrictMock<MockDraw>>;

// The model is f(g(x0, x1), x0): node 1 calls f on 2 and 3, node 2 calls g on 4 and 5, and 3, 4 and 5 are params.
// Its helper is g(x0, x0): node 10 calls g on the params 11 and 12. The store lists the eight nodes in `listed`: 1, 2,
// 3, 4, 5 of the model at 0 to 4, then 10, 11, 12 of the helper at 5 to 7. A node is drawn out of 8, then kept if a
// draw out of the cap times the most heat, 4 * 64 = 256, falls under its subtree's size capped at 4 times its heat. By
// default every node has the most heat, so 1 weighs 256, 2 and 10 weigh 192, the others 64. By default the first node
// is drawn and kept. A whole subtree is taken below 100 thousandths and a child below 500, at
// most 6 levels deep: a draw of 0 takes the whole subtree, 200 takes a child, 999 (the default) takes neither.
struct RandomCutMakerTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockGetHeat> get_heat;
    NiceMock<MockDraw> draw;
    cut_maker_t sut{get_node_count, get_node, get_heat, draw, 4, 100, 500, 6};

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
    std::vector<std::pair<expression*, node_id>> listed{{&model, 1},  {&model, 2},  {&model, 3},  {&model, 4},
                                                        {&model, 5},  {&helper, 10}, {&helper, 11}, {&helper, 12}};

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_node, get_node(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(draw, draw(8)).WillByDefault(Return(0));
        ON_CALL(get_heat, get_heat(_)).WillByDefault(Return(k_core_max_heat));
        ON_CALL(draw, draw(256)).WillByDefault(Return(0));
        ON_CALL(draw, draw(1000)).WillByDefault(Return(999));
        EXPECT_CALL(draw, draw(_)).Times(AnyNumber());
    }
};

}

TEST_F(RandomCutMakerTest, AnEmptyStoreGivesNoCutAndDrawsNothing) {
    listed.clear();
    EXPECT_CALL(get_node, get_node(_)).Times(0);
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_FALSE(sut.make_cut(model).has_value());
}

TEST_F(RandomCutMakerTest, ALeafDrawnAndKeptRootsACutOfItselfAfterOneWholeSubtreeChance) {
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 500, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(2));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 3, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, TheDrawnIndexIsLookedUpInTheStore) {
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(3));
    EXPECT_CALL(get_node, get_node(3)).WillOnce(Return(std::pair<expression*, node_id>{&model, 4}));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 4, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, ANodeOfAHelperRootsTheCutInTheHelper) {
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(5));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &helper, .root = 10, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, TheCutComesFromTheStoreWhateverExpressionIsPassed) {
    expression other{.parameter_count = 0, .roots = {}, .nodes = {}};
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(6));
    EXPECT_EQ(sut.make_cut(other), (cut{.expression = &helper, .root = 11, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, ANodeIsKeptWhenTheWeightDrawFallsUnderItsSubtreesSizeTimesItsHeat) {
    // Node 2 weighs 3 * 64 = 192: the largest draw under it keeps it.
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(191));
    EXPECT_EQ(sut.make_cut(model).value().root, 2u);
}

TEST_F(RandomCutMakerTest, ANodeIsRejectedWhenTheWeightDrawReachesItsSubtreesSizeTimesItsHeatAndAnotherIsDrawn) {
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(192));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(192));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 1u);
}

TEST_F(RandomCutMakerTest, ALeafAtTheMostHeatIsKeptOnlyByAWeightDrawUnderTheMostHeat) {
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(4));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(64));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(7));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(64));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(4));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(63));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 5, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, ASubtreeAsLargeAsTheCapAtTheMostHeatIsAlwaysKept) {
    // Node 1's subtree has 5 nodes, over the cap of 4: the largest weight draw keeps it.
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(255));
    EXPECT_EQ(sut.make_cut(model).value().root, 1u);
}

TEST_F(RandomCutMakerTest, ASubtreeIsWeighedByItsSizeBelowTheCap) {
    // With a cap of 6, the draw is out of 6 * 64 = 384 and node 1 weighs its 5 nodes times 64, 320: a weight draw of
    // 320 rejects it, one of 319 keeps it.
    cut_maker_t wide_sut{get_node_count, get_node, get_heat, draw, 6, 100, 500, 6};
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(384)).WillOnce(Return(320));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(384)).WillOnce(Return(319));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(wide_sut.make_cut(model).value().root, 1u);
}

TEST_F(RandomCutMakerTest, TheHeatOfTheDrawnRootIsRead) {
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(6));
    EXPECT_CALL(get_heat, get_heat(_)).Times(0);
    EXPECT_CALL(get_heat, get_heat(11)).WillOnce(Return(k_core_max_heat));
    EXPECT_EQ(sut.make_cut(model).value().root, 11u);
}

TEST_F(RandomCutMakerTest, ANodeWithTheLeastHeatWeighsItsSizeAlone) {
    // Node 2 at heat 1 weighs 3: a weight draw of 3 rejects it, one of 2 keeps it.
    ON_CALL(get_heat, get_heat(2)).WillByDefault(Return(k_core_min_heat));
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(3));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(2));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 2u);
}

TEST_F(RandomCutMakerTest, ANodeIsWeighedByItsHeatBetweenTheLeastAndTheMost) {
    // Node 2 at heat 10 weighs 30: a weight draw of 30 rejects it, one of 29 keeps it.
    ON_CALL(get_heat, get_heat(2)).WillByDefault(Return(10));
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(30));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(29));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 2u);
}

TEST_F(RandomCutMakerTest, AColdNodeIsRejectedByADrawThatKeepsAHotOneOfTheSameSize) {
    // Nodes 2 and 10 both weigh 3 nodes; 2 is cold (heat 1, weight 3), 10 hot (heat 64, weight 192). The same draw of
    // 3 rejects 2 and keeps 10.
    ON_CALL(get_heat, get_heat(2)).WillByDefault(Return(k_core_min_heat));
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(3));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(5));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(3));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 10u);
}

TEST_F(RandomCutMakerTest, TheHeatMultipliesTheCappedSizeNotTheWholeSubtree) {
    // Node 1 has 5 nodes, capped at 4; at heat 2 it weighs 8, not 10: a weight draw of 8 rejects it, one of 7 keeps it.
    ON_CALL(get_heat, get_heat(1)).WillByDefault(Return(2));
    InSequence order;
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(8));
    EXPECT_CALL(draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(7));
    EXPECT_CALL(draw, draw(1000)).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model).value().root, 1u);
}

TEST_F(RandomCutMakerTest, AWholeSubtreeDrawnAtTheRootSeversNothing) {
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, EveryChildNotTakenIsSeveredInOrder) {
    EXPECT_CALL(draw, draw(1000)).Times(3).WillRepeatedly(Return(999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}

TEST_F(RandomCutMakerTest, ATakenChildGrowsAndItsSeveredChildrenComeFirstDepthFirst) {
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
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999)).WillOnce(Return(200)).WillOnce(Return(0)).WillOnce(Return(999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {3}}));
}

TEST_F(RandomCutMakerTest, AChildAsDeepAsTheLimitIsSeveredWithoutADraw) {
    // At most 2 levels: node 2, one level down, takes no child; its children 4 and 5 are severed undrawn.
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 500, 2};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(200));  // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 2: not whole; 4 and 5 too deep
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // child 3: severed
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, AWholeSubtreeIsTakenWhateverTheDepthLimit) {
    cut_maker_t shallow_sut{get_node_count, get_node, get_heat, draw, 4, 100, 500, 1};
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(shallow_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, TheDrawsAreTheRootThenItsWeightThenTheWholeSubtreeChanceBeforeEachNodesChildrenInOrder) {
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 500, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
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
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(100)).WillOnce(Return(500)).WillOnce(Return(500));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}
