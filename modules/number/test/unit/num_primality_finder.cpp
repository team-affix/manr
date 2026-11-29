#include <cstdint>
#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/num_primality_finder.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockGetMaxValue {
    MOCK_METHOD(uint32_t, get_max_value, (), (const));
};
struct MockGetSieved {
    MOCK_METHOD(uint32_t, get_sieved, (), (const));
};
struct MockExtend {
    MOCK_METHOD(void, extend, (uint32_t));
};
struct MockGetComposite {
    MOCK_METHOD(bool, get_composite, (uint32_t), (const));
};

struct NumPrimalityFinderTest : ::testing::Test {
    NumPrimalityFinderTest() {
        ON_CALL(get_max_value, get_max_value()).WillByDefault(Return(100));
        ON_CALL(get_sieved, get_sieved()).WillByDefault(Return(20));
    }

    ::testing::NiceMock<MockGetMaxValue> get_max_value;
    ::testing::NiceMock<MockGetSieved> get_sieved;
    ::testing::NiceMock<MockExtend> extend;
    ::testing::NiceMock<MockGetComposite> get_composite;
    num_primality_finder<MockGetMaxValue, MockGetSieved, MockExtend, MockGetComposite> finder{
        get_max_value, get_sieved, extend, get_composite};
};

}

TEST_F(NumPrimalityFinderTest, NothingBelowTwoIsPrime) {
    EXPECT_CALL(extend, extend(_)).Times(0);
    EXPECT_EQ(finder.find_primality(1), std::optional<bool>(false));
    EXPECT_EQ(finder.find_primality(-7), std::optional<bool>(false));
}

TEST_F(NumPrimalityFinderTest, AValuePastTheMaxValueHasNoAnswer) {
    EXPECT_CALL(extend, extend(_)).Times(0);
    EXPECT_FALSE(finder.find_primality(101).has_value());
}

TEST_F(NumPrimalityFinderTest, ASievedValueIsPrimeWhenNotComposite) {
    EXPECT_CALL(extend, extend(_)).Times(0);
    EXPECT_CALL(get_composite, get_composite(13)).WillOnce(Return(false));
    EXPECT_CALL(get_composite, get_composite(15)).WillOnce(Return(true));
    EXPECT_EQ(finder.find_primality(13), std::optional<bool>(true));
    EXPECT_EQ(finder.find_primality(15), std::optional<bool>(false));
}

TEST_F(NumPrimalityFinderTest, TheSieveIsDoubledPastItsBound) {
    EXPECT_CALL(extend, extend(40));
    finder.find_primality(23);
}

TEST_F(NumPrimalityFinderTest, TheSieveIsExtendedToAValuePastItsDouble) {
    EXPECT_CALL(extend, extend(57));
    finder.find_primality(57);
}

TEST_F(NumPrimalityFinderTest, TheExtensionStopsAtTheMaxValue) {
    ON_CALL(get_sieved, get_sieved()).WillByDefault(Return(60));
    EXPECT_CALL(extend, extend(100));
    finder.find_primality(97);
}
