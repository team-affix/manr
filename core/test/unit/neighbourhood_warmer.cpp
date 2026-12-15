#include <cstddef>
#include <optional>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/neighbourhood_warmer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};
struct MockGetParent {
    MOCK_METHOD(std::optional<node_id>, get_parent, (node_id), (const));
};
struct MockSetHeat {
    MOCK_METHOD(void, set_heat, (node_id, size_t));
};

// A chain of nine nodes of the model, each the parent of the one before: 1 is under 2, 2 under 3, …, 8 under 9, and 9
// a root. The model has one caller, so it is reached.
using warmer_t =
    neighbourhood_warmer<NiceMock<MockGetCallers>, NiceMock<MockGetParent>, NiceMock<MockSetHeat>>;

struct NeighbourhoodWarmerTest : public ::testing::Test {
    NiceMock<MockGetCallers> get_callers;
    NiceMock<MockGetParent> get_parent;
    NiceMock<MockSetHeat> set_heat;
    warmer_t sut{get_callers, get_parent, set_heat};
    expression model{.parameter_count = 1, .roots = {9}, .nodes = {}};

    void SetUp() override {
        ON_CALL(get_callers, get_callers(_)).WillByDefault(Return(1));
        ON_CALL(get_parent, get_parent(_)).WillByDefault([](node_id id) -> std::optional<node_id> {
            if (id >= 9) return std::nullopt;
            return id + 1;
        });
    }
};

}

TEST_F(NeighbourhoodWarmerTest, TheWrittenNodeAndTheSixLevelsAboveItAreGivenTheMostHeatFromTheBottomUp) {
    InSequence order;
    for (node_id id = 1; id <= 7; ++id)
        EXPECT_CALL(set_heat, set_heat(id, k_core_max_heat));
    sut.warm_neighbourhood(model, 1);
}

TEST_F(NeighbourhoodWarmerTest, NothingAboveTheDepthIsWarmed) {
    EXPECT_CALL(set_heat, set_heat(_, _)).Times(7);
    EXPECT_CALL(set_heat, set_heat(8, _)).Times(0);
    EXPECT_CALL(set_heat, set_heat(9, _)).Times(0);
    sut.warm_neighbourhood(model, 1);
}

TEST_F(NeighbourhoodWarmerTest, TheWarmingStopsAtARoot) {
    InSequence order;
    EXPECT_CALL(set_heat, set_heat(7, k_core_max_heat));
    EXPECT_CALL(set_heat, set_heat(8, k_core_max_heat));
    EXPECT_CALL(set_heat, set_heat(9, k_core_max_heat));
    sut.warm_neighbourhood(model, 7);
}

TEST_F(NeighbourhoodWarmerTest, AWrittenRootAloneIsWarmed) {
    EXPECT_CALL(set_heat, set_heat(_, _)).Times(0);
    EXPECT_CALL(set_heat, set_heat(9, k_core_max_heat)).Times(1);
    sut.warm_neighbourhood(model, 9);
}

TEST_F(NeighbourhoodWarmerTest, TheDepthGivenIsHowManyLevelsAboveAreWarmed) {
    warmer_t shallow_sut{get_callers, get_parent, set_heat, 2};
    InSequence order;
    EXPECT_CALL(set_heat, set_heat(3, k_core_max_heat));
    EXPECT_CALL(set_heat, set_heat(4, k_core_max_heat));
    EXPECT_CALL(set_heat, set_heat(5, k_core_max_heat));
    EXPECT_CALL(set_heat, set_heat(6, _)).Times(0);
    shallow_sut.warm_neighbourhood(model, 3);
}

TEST_F(NeighbourhoodWarmerTest, ADepthOfZeroWarmsTheWrittenNodeAlone) {
    warmer_t flat_sut{get_callers, get_parent, set_heat, 0};
    EXPECT_CALL(set_heat, set_heat(_, _)).Times(0);
    EXPECT_CALL(set_heat, set_heat(4, k_core_max_heat)).Times(1);
    flat_sut.warm_neighbourhood(model, 4);
}

TEST_F(NeighbourhoodWarmerTest, TheCallersOfTheWrittenExpressionAreRead) {
    EXPECT_CALL(get_callers, get_callers(&model)).WillOnce(Return(2));
    EXPECT_CALL(set_heat, set_heat(_, _)).Times(7);
    sut.warm_neighbourhood(model, 1);
}

TEST_F(NeighbourhoodWarmerTest, AnExpressionTheModelDoesNotReachIsLeftAloneAndNothingIsReadOrSet) {
    ON_CALL(get_callers, get_callers(&model)).WillByDefault(Return(0));
    EXPECT_CALL(get_parent, get_parent(_)).Times(0);
    EXPECT_CALL(set_heat, set_heat(_, _)).Times(0);
    sut.warm_neighbourhood(model, 1);
}
