#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/synthesizer_registry.hpp"

namespace {

int first_target;
int second_target;
int third_target;

struct SynthesizerRegistryTest : public ::testing::Test {
    registered_synthesizer first{.synthesizer = &first_target, .synthesize = nullptr};
    registered_synthesizer second{.synthesizer = &second_target, .synthesize = nullptr};
    registered_synthesizer third{.synthesizer = &third_target, .synthesize = nullptr};
};

}

TEST_F(SynthesizerRegistryTest, AnEmptyRegistryHoldsNoSynthesizer) {
    const synthesizer_registry sut{{}};
    EXPECT_TRUE(sut.get_synthesizers().empty());
}

TEST_F(SynthesizerRegistryTest, TheSynthesizersItIsMadeWithAreKeptInOrder) {
    const synthesizer_registry sut{{second, first}};
    EXPECT_EQ(sut.get_synthesizers(), (std::vector<registered_synthesizer>{second, first}));
}

TEST_F(SynthesizerRegistryTest, AddedSynthesizersComeAfterThoseBeforeInTheOrderAdded) {
    synthesizer_registry sut{{first}};
    sut.add_synthesizer(third);
    sut.add_synthesizer(second);
    EXPECT_EQ(sut.get_synthesizers(), (std::vector<registered_synthesizer>{first, third, second}));
}

TEST_F(SynthesizerRegistryTest, TheSameSynthesizerAddedTwiceIsKeptTwice) {
    synthesizer_registry sut{{}};
    sut.add_synthesizer(first);
    sut.add_synthesizer(first);
    EXPECT_EQ(sut.get_synthesizers(), (std::vector<registered_synthesizer>{first, first}));
}
