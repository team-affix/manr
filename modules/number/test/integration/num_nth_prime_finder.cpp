#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/num_nth_prime_finder.hpp"
#include "infrastructure/num_primality_finder.hpp"
#include "infrastructure/num_prime_store.hpp"
#include "infrastructure/num_sieve_extender.hpp"
#include "value_objects/integer.hpp"

namespace {

using extender_t = num_sieve_extender<num_prime_store>;

// the finders over one real sieve up to 1000
struct NumNthPrimeFinderIntegrationTest : ::testing::Test {
    num_prime_store store{1000};
    extender_t extender{store};
    num_nth_prime_finder<num_prime_store, num_prime_store, num_prime_store, extender_t, num_prime_store>
        nth_prime_finder{store, store, store, extender, store};
    num_primality_finder<num_prime_store, num_prime_store, extender_t, num_prime_store> primality_finder{
        store, store, extender, store};
};

}

TEST_F(NumNthPrimeFinderIntegrationTest, TheNthPrimeCountsFromZero) {
    EXPECT_EQ(nth_prime_finder.find_nth_prime(0), std::optional<integer>(2));
    EXPECT_EQ(nth_prime_finder.find_nth_prime(4), std::optional<integer>(11));
    EXPECT_EQ(nth_prime_finder.find_nth_prime(30), std::optional<integer>(127));
}

TEST_F(NumNthPrimeFinderIntegrationTest, ANegativeIndexHasNoPrime) {
    EXPECT_FALSE(nth_prime_finder.find_nth_prime(-1).has_value());
}

TEST_F(NumNthPrimeFinderIntegrationTest, APrimePastTheRangeHasNoAnswer) {
    EXPECT_EQ(nth_prime_finder.find_nth_prime(167), std::optional<integer>(997));
    EXPECT_FALSE(nth_prime_finder.find_nth_prime(168).has_value());
}

TEST_F(NumNthPrimeFinderIntegrationTest, AnswersStayRightAsTheSieveGrows) {
    EXPECT_EQ(primality_finder.find_primality(3), std::optional<bool>(true));
    EXPECT_EQ(primality_finder.find_primality(997), std::optional<bool>(true));
    EXPECT_EQ(nth_prime_finder.find_nth_prime(1), std::optional<integer>(3));
}
