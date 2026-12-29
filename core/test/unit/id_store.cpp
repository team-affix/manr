#include <gtest/gtest.h>
#include "infrastructure/id_store.hpp"

namespace {

struct IdStoreTest : public ::testing::Test {
    id_store sut;
};

}

TEST_F(IdStoreTest, TheNextIdStartsAtZero) {
    EXPECT_EQ(sut.get_next_id(), 0u);
}

TEST_F(IdStoreTest, TheNextIdIsTheOneLastSet) {
    sut.set_next_id(7);
    sut.set_next_id(4);
    EXPECT_EQ(sut.get_next_id(), 4u);
}

TEST_F(IdStoreTest, TwoStoresKeepTheirOwnNextId) {
    id_store other;
    sut.set_next_id(3);
    EXPECT_EQ(other.get_next_id(), 0u);
}
