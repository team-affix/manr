#include <cstddef>
#include <cstdint>
#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/num_nth_prime_finder.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockGetPrimeCount {
    MOCK_METHOD(size_t, get_prime_count, (), (const));
};
struct MockGetSieved {
    MOCK_METHOD(uint32_t, get_sieved, (), (const));
};
struct MockGetMaxValue {
    MOCK_METHOD(uint32_t, get_max_value, (), (const));
};
struct MockExtend {
    MOCK_METHOD(void, extend, (uint32_t));
};
struct MockGetPrime {
    MOCK_METHOD(uint32_t, get_prime, (size_t), (const));
};

struct NumNthPrimeFinderTest : ::testing::Test {
    NumNthPrimeFinderTest() {
        ON_CALL(get_max_value, get_max_value()).WillByDefault(Return(1000));
        ON_CALL(get_prime, get_prime(4)).WillByDefault(Return(11));
    }

    ::testing::NiceMock<MockGetPrimeCount> get_prime_count;
    ::testing::NiceMock<MockGetSieved> get_sieved;
    ::testing::NiceMock<MockGetMaxValue> get_max_value;
    ::testing::NiceMock<MockExtend> extend;
    ::testing::NiceMock<MockGetPrime> get_prime;
    num_nth_prime_finder<MockGetPrimeCount, MockGetSieved, MockGetMaxValue, MockExtend, MockGetPrime> finder{
        get_prime_count, get_sieved, get_max_value, extend, get_prime};
};

}

TEST_F(NumNthPrimeFinderTest, ANegativeIndexHasNoPrime) {
    EXPECT_CALL(extend, extend(_)).Times(0);
    EXPECT_FALSE(finder.find_nth_prime(-1).has_value());
}

TEST_F(NumNthPrimeFinderTest, AListedPrimeIsReadWithoutExtending) {
    ON_CALL(get_prime_count, get_prime_count()).WillByDefault(Return(18));
    EXPECT_CALL(extend, extend(_)).Times(0);
    EXPECT_EQ(finder.find_nth_prime(4), std::optional<integer>(11));
}

TEST_F(NumNthPrimeFinderTest, TheSieveIsExtendedByDoublingUntilThePrimeIsListed) {
    EXPECT_CALL(get_prime_count, get_prime_count()).WillOnce(Return(0)).WillRepeatedly(Return(18));
    ON_CALL(get_sieved, get_sieved()).WillByDefault(Return(1));
    EXPECT_CALL(extend, extend(66));
    EXPECT_EQ(finder.find_nth_prime(4), std::optional<integer>(11));
}

TEST_F(NumNthPrimeFinderTest, TheExtensionStopsAtTheMaxValue) {
    ON_CALL(get_prime_count, get_prime_count()).WillByDefault(Return(2));
    EXPECT_CALL(get_sieved, get_sieved()).WillOnce(Return(600)).WillOnce(Return(600)).WillRepeatedly(Return(1000));
    EXPECT_CALL(extend, extend(1000));
    EXPECT_FALSE(finder.find_nth_prime(4).has_value());
}
