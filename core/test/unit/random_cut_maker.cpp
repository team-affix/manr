#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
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
// is drawn and kept. A whole subtree is taken below 100 thousandths, a node stops (severs every child) below 200, and
// otherwise each child is taken with mean 800 over the child count: every call has 2 children, so a child is taken by
// a draw out of 2000 below 800, at most 6 levels deep. Out of 1000, a draw of 0 takes the whole subtree, 150 stops,
// 999 (the default) does neither; out of 2000, 200 takes a child, 1999 (the default) severs it.
struct RandomCutMakerTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockGetHeat> get_heat;
    NiceMock<MockDraw> draw;
    cut_maker_t sut{get_node_count, get_node, get_heat, draw, 4, 100, 200, 800, 6};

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
        ON_CALL(draw, draw(2000)).WillByDefault(Return(1999));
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
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 200, 800, 6};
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
    cut_maker_t wide_sut{get_node_count, get_node, get_heat, draw, 6, 100, 200, 800, 6};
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
    EXPECT_CALL(draw, draw(1000)).Times(2).WillRepeatedly(Return(999));
    EXPECT_CALL(draw, draw(2000)).Times(2).WillRepeatedly(Return(1999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}

TEST_F(RandomCutMakerTest, ATakenChildGrowsAndItsSeveredChildrenComeFirstDepthFirst) {
    EXPECT_CALL(draw, draw(2000))
        .WillOnce(Return(200))
        .WillOnce(Return(1999))
        .WillOnce(Return(1999))
        .WillOnce(Return(1999));
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, AWholeSubtreeTakenBelowTheRootSeversNothingUnderIt) {
    InSequence order;
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));  // node 1: not stopped
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(200));  // child 2: taken
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));    // node 2: whole
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(1999)); // child 3: severed
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {3}}));
}

TEST_F(RandomCutMakerTest, AStoppedNodeSeversEveryChildWithoutDrawingForAny) {
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 200, 800, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(150));  // node 1: stopped; 2 and 3 severed undrawn
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}

TEST_F(RandomCutMakerTest, AStoppedNodeBelowTheRootSeversItsChildrenAndTheCutGoesOnElsewhere) {
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 200, 800, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not stopped
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(200));  // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 2: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(0));    // node 2: stopped; 4 and 5 severed undrawn
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(200));  // child 3: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 3: not whole, a param
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5}}));
}

TEST_F(RandomCutMakerTest, AStopDrawJustUnderTheChanceStopsAndOneAtItDoesNot) {
    InSequence order;
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(200));  // node 1: not stopped
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(200));  // child 2: taken
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));  // node 2: not whole
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(199));  // node 2: stopped
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(1999)); // child 3: severed
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, EachChildIsDrawnOutOfAThousandTimesTheChildCountAndTakenUnderTheMean) {
    // Node 1 has 2 children, each drawn out of 2 * 1000: 799, just under the mean, takes child 2; 800 severs child 3.
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 200, 800, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 1: not stopped
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(799));  // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 2: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(0));    // node 2: stopped
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(800));  // child 3: severed
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, AnOnlyChildIsAlwaysTakenWhenTheMeanIsAtLeastAThousand) {
    // h(h(x0)): node 20 calls h on 21, which calls h on the param 22. With a mean of 1500 (and a stop of 400, so
    // still subcritical), an only child is drawn out of 1000 and even the largest draw, 999, takes it.
    const std::shared_ptr<const function_definition> h = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression chain{.parameter_count = 1,
                     .roots = {20},
                     .nodes = {{20, node{.content = node::call{.definition = h, .children = {21}}}},
                               {21, node{.content = node::call{.definition = h, .children = {22}}}},
                               {22, node{.content = node::param{.index = 0}}}}};
    listed = {{&chain, 20}, {&chain, 21}, {&chain, 22}};
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 400, 1500, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(3)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 20: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 20: not stopped
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // child 21: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 21: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(400));  // node 21: not stopped
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // child 22: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));  // node 22: not whole, a param
    EXPECT_EQ(strict_sut.make_cut(chain), (cut{.expression = &chain, .root = 20, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, AMeanOverAThousandTakesEachOfTwoChildrenWithChanceTheMeanOverTwoThousand) {
    cut_maker_t wide_mean_sut{get_node_count, get_node, get_heat, draw, 4, 100, 400, 1500, 2};
    InSequence order;
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));   // node 1: not whole
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));   // node 1: not stopped
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(1500));  // child 2: severed
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(1499));  // child 3: taken
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));   // node 3: not whole, a param
    EXPECT_EQ(wide_mean_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2}}));
}

TEST_F(RandomCutMakerTest, AChildAsDeepAsTheLimitIsSeveredWithoutADraw) {
    // At most 2 levels: node 2, one level down, takes no child; its children 4 and 5 are severed undrawn.
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 200, 800, 2};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 1: not stopped
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(200));   // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 2: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 2: not stopped; 4 and 5 too deep
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(1999));  // child 3: severed
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {4, 5, 3}}));
}

TEST_F(RandomCutMakerTest, AWholeSubtreeIsTakenWhateverTheDepthLimit) {
    cut_maker_t shallow_sut{get_node_count, get_node, get_heat, draw, 4, 100, 200, 800, 1};
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(0));
    EXPECT_EQ(shallow_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {}}));
}

TEST_F(RandomCutMakerTest, TheDrawsAreTheRootItsWeightThenPerNodeWholeAndStopBeforeItsChildrenInOrder) {
    StrictMock<MockDraw> strict_draw;
    strict_cut_maker_t strict_sut{get_node_count, get_node, get_heat, strict_draw, 4, 100, 200, 800, 6};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(8)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(256)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 1: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 1: not stopped
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(200));   // child 2: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 2: not whole
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 2: not stopped
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(200));   // child 4: taken
    EXPECT_CALL(strict_draw, draw(1000)).WillOnce(Return(999));   // node 4: not whole, a param
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(1999));  // child 5: severed
    EXPECT_CALL(strict_draw, draw(2000)).WillOnce(Return(1999));  // child 3: severed
    EXPECT_EQ(strict_sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {5, 3}}));
}

TEST_F(RandomCutMakerTest, AChanceAtTheThresholdIsNotTaken) {
    InSequence order;
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(100));  // node 1: not whole
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(200));  // node 1: not stopped
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(800));  // child 2: severed
    EXPECT_CALL(draw, draw(2000)).WillOnce(Return(800));  // child 3: severed
    EXPECT_EQ(sut.make_cut(model), (cut{.expression = &model, .root = 1, .frontier = {2, 3}}));
}

#ifdef DEBUG
TEST_F(RandomCutMakerTest, ASupercriticalSettingThrows) {
    // With no stop, a mean of 1000 takes one child on average: not fewer, so not subcritical.
    cut_maker_t supercritical_sut{get_node_count, get_node, get_heat, draw, 4, 100, 0, 1000, 6};
    EXPECT_THROW(supercritical_sut.make_cut(model), std::logic_error);
}

TEST_F(RandomCutMakerTest, ASettingJustUnderCriticalDoesNotThrow) {
    cut_maker_t subcritical_sut{get_node_count, get_node, get_heat, draw, 4, 100, 0, 999, 6};
    EXPECT_NO_THROW(subcritical_sut.make_cut(model));
}

TEST_F(RandomCutMakerTest, AStopChanceOverAThousandThrows) {
    cut_maker_t overstopped_sut{get_node_count, get_node, get_heat, draw, 4, 100, 1001, 0, 6};
    EXPECT_THROW(overstopped_sut.make_cut(model), std::logic_error);
}
#endif
