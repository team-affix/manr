#include <gtest/gtest.h>
#include "infrastructure/exhaustive_stopper.hpp"

namespace {

struct ExhaustiveStopperTest : public ::testing::Test {
    exhaustive_stopper sut;
};

}

TEST_F(ExhaustiveStopperTest, TheSearchNeverStopsEarly) {
    EXPECT_FALSE(sut.stop_search());
}
