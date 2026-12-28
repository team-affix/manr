#include <set>
#include <gtest/gtest.h>
#include "infrastructure/number_mixer.hpp"

namespace {

struct NumberMixerTest : public ::testing::Test {
    number_mixer sut;
};

}

TEST_F(NumberMixerTest, TheSameNumberMixesTheSame) {
    EXPECT_EQ(sut.mix_number(42), sut.mix_number(42));
}

TEST_F(NumberMixerTest, NeighbouringNumbersMixApart) {
    std::set<uint64_t> mixed;
    for (uint64_t number = 0; number < 1000; ++number)
        mixed.insert(sut.mix_number(number) % 1000003);
    EXPECT_GT(mixed.size(), 990u);
}
