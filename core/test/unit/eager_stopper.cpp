#include <gtest/gtest.h>
#include "infrastructure/eager_stopper.hpp"

namespace {

struct EagerStopperTest : public ::testing::Test {
    eager_stopper sut;
};

}

TEST_F(EagerStopperTest, TheSearchStopsAtTheFirstImprovement) {
    EXPECT_TRUE(sut.stop_search());
}
