#include <cstddef>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/odds_chooser.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

struct OddsChooserTest : public ::testing::Test {
    NiceMock<MockChoose> choose;
    odds_chooser<NiceMock<MockChoose>> sut{choose};
};

}

TEST_F(OddsChooserTest, OffersEveryWayInOrderWeighedByItsOdds) {
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {5, 1, 7}})).WillOnce(Return(2));
    EXPECT_EQ(sut.choose_odds({5, 1, 7}), 2u);
}

TEST_F(OddsChooserTest, AWayOfNoOddsIsNoOptionAndTheIndexIsAmongAllWays) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {3, 4}})).WillOnce(Return(1));
    EXPECT_EQ(sut.choose_odds({0, 3, 0, 4}), 3u);
}

TEST_F(OddsChooserTest, TheOneWayWithOddsIsTakenWithoutAChoice) {
    StrictMock<MockChoose> strict_choose;
    odds_chooser<StrictMock<MockChoose>> chooser{strict_choose};
    EXPECT_EQ(chooser.choose_odds({0, 9, 0}), 1u);
}

TEST_F(OddsChooserTest, NoWayWithOddsIsRefused) {
    EXPECT_THROW(sut.choose_odds({0, 0}), std::logic_error);
}
