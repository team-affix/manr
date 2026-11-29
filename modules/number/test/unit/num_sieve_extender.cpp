#include <cstdint>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/num_sieve_extender.hpp"

using ::testing::_;
using ::testing::ElementsAre;

namespace {

struct MockSetSieve {
    MOCK_METHOD(void, set_sieve, (uint32_t, std::vector<bool>, std::vector<uint32_t>));
};

struct NumSieveExtenderTest : ::testing::Test {
    ::testing::NiceMock<MockSetSieve> set_sieve;
    num_sieve_extender<MockSetSieve> extender{set_sieve};
};

}

TEST_F(NumSieveExtenderTest, TheSieveListsWhichNumbersAreCompositeAndThePrimesInOrder) {
    EXPECT_CALL(set_sieve, set_sieve(10u, ElementsAre(true, true, false, false, true, false, true, false, true, true,
                                                      true),
                                     ElementsAre(2u, 3u, 5u, 7u)));
    extender.extend(10);
}

TEST_F(NumSieveExtenderTest, ASquareOfAPrimeIsComposite) {
    EXPECT_CALL(set_sieve, set_sieve(49u, _, ElementsAre(2u, 3u, 5u, 7u, 11u, 13u, 17u, 19u, 23u, 29u, 31u,
                                                                  37u, 41u, 43u, 47u)));
    extender.extend(49);
}

TEST_F(NumSieveExtenderTest, ASieveToOneHoldsNoPrime) {
    EXPECT_CALL(set_sieve, set_sieve(1u, ElementsAre(true, true), ElementsAre()));
    extender.extend(1);
}
