#include <cstddef>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_cooler.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetHeat {
    MOCK_METHOD(size_t, get_heat, (node_id), (const));
};
struct MockSetHeat {
    MOCK_METHOD(void, set_heat, (node_id, size_t));
};

// The node cooled is 7.
struct NodeCoolerTest : public ::testing::Test {
    NiceMock<MockGetHeat> get_heat;
    NiceMock<MockSetHeat> set_heat;
    node_cooler<NiceMock<MockGetHeat>, NiceMock<MockSetHeat>> sut{get_heat, set_heat};
};

}

TEST_F(NodeCoolerTest, TheMostHeatIsHalved) {
    EXPECT_CALL(get_heat, get_heat(7)).WillOnce(Return(k_core_max_heat));
    EXPECT_CALL(set_heat, set_heat(7, k_core_max_heat / 2)).Times(1);
    sut.cool_node(7);
}

TEST_F(NodeCoolerTest, AnOddHeatIsHalvedRoundingDown) {
    EXPECT_CALL(get_heat, get_heat(7)).WillOnce(Return(5));
    EXPECT_CALL(set_heat, set_heat(7, 2)).Times(1);
    sut.cool_node(7);
}

TEST_F(NodeCoolerTest, AHeatOfTwoFallsToTheLeast) {
    EXPECT_CALL(get_heat, get_heat(7)).WillOnce(Return(2));
    EXPECT_CALL(set_heat, set_heat(7, k_core_min_heat)).Times(1);
    sut.cool_node(7);
}

TEST_F(NodeCoolerTest, AHeatOfThreeFallsToTheLeast) {
    EXPECT_CALL(get_heat, get_heat(7)).WillOnce(Return(3));
    EXPECT_CALL(set_heat, set_heat(7, k_core_min_heat)).Times(1);
    sut.cool_node(7);
}

TEST_F(NodeCoolerTest, ANodeAtTheLeastHeatIsLeftAsItIs) {
    EXPECT_CALL(get_heat, get_heat(7)).WillOnce(Return(k_core_min_heat));
    EXPECT_CALL(set_heat, set_heat(_, _)).Times(0);
    sut.cool_node(7);
}
