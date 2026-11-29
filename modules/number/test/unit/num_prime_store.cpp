#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/num_prime_store.hpp"

namespace {

struct NumPrimeStoreTest : ::testing::Test {
    num_prime_store store{1000};
};

}

TEST_F(NumPrimeStoreTest, AFreshStoreHasSievedNothing) {
    EXPECT_EQ(store.get_max_value(), 1000u);
    EXPECT_EQ(store.get_sieved(), 1u);
    EXPECT_TRUE(store.get_composite(0));
    EXPECT_TRUE(store.get_composite(1));
    EXPECT_EQ(store.get_prime_count(), 0u);
}

TEST_F(NumPrimeStoreTest, ASetSieveReadsBack) {
    store.set_sieve(7, {true, true, false, false, true, false, true, false}, {2, 3, 5, 7});
    EXPECT_EQ(store.get_sieved(), 7u);
    EXPECT_FALSE(store.get_composite(5));
    EXPECT_TRUE(store.get_composite(6));
    EXPECT_EQ(store.get_prime_count(), 4u);
    EXPECT_EQ(store.get_prime(3), 7u);
    EXPECT_EQ(store.get_max_value(), 1000u);
}

TEST_F(NumPrimeStoreTest, ASetSieveReplacesTheLastOne) {
    store.set_sieve(7, {true, true, false, false, true, false, true, false}, {2, 3, 5, 7});
    store.set_sieve(3, {true, true, false, false}, {2, 3});
    EXPECT_EQ(store.get_sieved(), 3u);
    EXPECT_EQ(store.get_prime_count(), 2u);
}
