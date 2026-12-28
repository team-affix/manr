#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/weighted_chooser.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Return;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

struct WeightedChooserTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    weighted_chooser<NiceMock<MockDraw>> sut{draw};
};

}

TEST_F(WeightedChooserTest, OptionsWithNoWeightsAreDrawnOutOfTheirCount) {
    EXPECT_CALL(draw, draw(7u)).WillOnce(Return(4));
    EXPECT_EQ(sut.choose(choice_options{.count = 7, .weights = {}}), 4u);
}

TEST_F(WeightedChooserTest, WeightedOptionsAreDrawnOutOfTheirTotalWeight) {
    EXPECT_CALL(draw, draw(10u)).WillOnce(Return(0));
    sut.choose(choice_options{.count = 3, .weights = {2, 3, 5}});
}

TEST_F(WeightedChooserTest, AnOptionHoldsTheDrawsOfItsShareOfTheTotalInOrder) {
    const choice_options options{.count = 3, .weights = {2, 3, 5}};
    ON_CALL(draw, draw(10u)).WillByDefault(Return(1));
    EXPECT_EQ(sut.choose(options), 0u);
    ON_CALL(draw, draw(10u)).WillByDefault(Return(2));
    EXPECT_EQ(sut.choose(options), 1u);
    ON_CALL(draw, draw(10u)).WillByDefault(Return(4));
    EXPECT_EQ(sut.choose(options), 1u);
    ON_CALL(draw, draw(10u)).WillByDefault(Return(5));
    EXPECT_EQ(sut.choose(options), 2u);
    ON_CALL(draw, draw(10u)).WillByDefault(Return(9));
    EXPECT_EQ(sut.choose(options), 2u);
}

TEST_F(WeightedChooserTest, AnOptionOfNoWeightIsNeverChosen) {
    const choice_options options{.count = 3, .weights = {0, 4, 0}};
    for (size_t drawn = 0; drawn < 4; ++drawn) {
        ON_CALL(draw, draw(4u)).WillByDefault(Return(drawn));
        EXPECT_EQ(sut.choose(options), 1u);
    }
}
