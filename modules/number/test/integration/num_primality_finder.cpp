#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/num_primality_finder.hpp"
#include "infrastructure/num_prime_store.hpp"
#include "infrastructure/num_sieve_extender.hpp"
#include "value_objects/integer.hpp"

namespace {

using extender_t = num_sieve_extender<num_prime_store>;

// the finder over one real sieve up to 1000
struct NumPrimalityFinderIntegrationTest : ::testing::Test {
    num_prime_store store{1000};
    extender_t extender{store};
    num_primality_finder<num_prime_store, num_prime_store, extender_t, num_prime_store> finder{store, store, extender,
                                                                                               store};
};

}

TEST_F(NumPrimalityFinderIntegrationTest, PrimalityIsDecidedWithinTheRange) {
    EXPECT_EQ(finder.find_primality(97), std::optional<bool>(true));
    EXPECT_EQ(finder.find_primality(91), std::optional<bool>(false));
    EXPECT_EQ(finder.find_primality(1), std::optional<bool>(false));
    EXPECT_EQ(finder.find_primality(-7), std::optional<bool>(false));
    EXPECT_FALSE(finder.find_primality(1009).has_value());
}
