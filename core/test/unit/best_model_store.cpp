#include <limits>
#include <string>
#include <gtest/gtest.h>
#include "infrastructure/best_model_store.hpp"

namespace {

struct BestModelStoreTest : public ::testing::Test {
    best_model_store sut;
};

}

TEST_F(BestModelStoreTest, ANewStoreHoldsTheLargestSizeSoAnyModelIsSmaller) {
    EXPECT_EQ(sut.get_size(), std::numeric_limits<size_t>::max());
}

TEST_F(BestModelStoreTest, ANewStoreHoldsIterationZeroAndNothingPrinted) {
    EXPECT_EQ(sut.get_iteration(), 0u);
    EXPECT_EQ(sut.get_printed(), "");
}

TEST_F(BestModelStoreTest, TheBestSetIsGivenBack) {
    sut.set_best(7, 3, "and(x0, x1)");
    EXPECT_EQ(sut.get_size(), 7u);
    EXPECT_EQ(sut.get_iteration(), 3u);
    EXPECT_EQ(sut.get_printed(), "and(x0, x1)");
}

TEST_F(BestModelStoreTest, SettingTheBestReplacesTheOneBeforeEvenWhenLarger) {
    sut.set_best(3, 1, "x0");
    sut.set_best(9, 4, "or(x0, x1)");
    EXPECT_EQ(sut.get_size(), 9u);
    EXPECT_EQ(sut.get_iteration(), 4u);
    EXPECT_EQ(sut.get_printed(), "or(x0, x1)");
}
