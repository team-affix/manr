#include <any>
#include <gtest/gtest.h>
#include "infrastructure/integer_pair_comparer.hpp"
#include "value_objects/integer_pair.hpp"

namespace {

struct IntegerPairComparerTest : public ::testing::Test {
    integer_pair_comparer sut;
    std::any pair = std::any(integer_pair{.first = integer(1), .second = integer(2)});
};

}

TEST_F(IntegerPairComparerTest, PairsWithEqualIntegersInOrderAreEqual) {
    EXPECT_TRUE(sut(pair, std::any(integer_pair{.first = integer(1), .second = integer(2)})));
}

TEST_F(IntegerPairComparerTest, PairsWithTheirIntegersSwappedDiffer) {
    EXPECT_FALSE(sut(pair, std::any(integer_pair{.first = integer(2), .second = integer(1)})));
}
