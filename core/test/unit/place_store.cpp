#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/place_store.hpp"

namespace {

struct PlaceStoreTest : public ::testing::Test {
    place_store sut;
    expression model{.parameter_count = 0, .roots = {}, .nodes = {}};
};

}

TEST_F(PlaceStoreTest, KeepsThePlaceLastSet) {
    sut.set_place(&model, 3);
    sut.set_place(&model, 5);
    EXPECT_EQ(sut.get_place(), (std::pair<expression*, node_id>{&model, 5}));
}
