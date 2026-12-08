#include <gtest/gtest.h>
#include "infrastructure/name_maker.hpp"

namespace {

struct NameMakerTest : public ::testing::Test {
    name_maker sut;
};

}

TEST_F(NameMakerTest, TheFirstNameIsF1) {
    EXPECT_EQ(sut.make_name(), "f1");
}

TEST_F(NameMakerTest, EachNameIsNewCountingUp) {
    sut.make_name();
    EXPECT_EQ(sut.make_name(), "f2");
    EXPECT_EQ(sut.make_name(), "f3");
}

TEST_F(NameMakerTest, TwoMakersCountIndependently) {
    sut.make_name();
    name_maker other;
    EXPECT_EQ(other.make_name(), "f1");
    EXPECT_EQ(sut.make_name(), "f2");
}
