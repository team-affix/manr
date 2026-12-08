#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_pair_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_pair.hpp"

namespace {

struct IntegerPairCallableTest : public ::testing::Test {
    integer_pair_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any argument0, std::any argument1) {
        const std::any arguments[] = {std::move(argument0), std::move(argument1)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(IntegerPairCallableTest, PairsItsTwoArgumentsInOrder) {
    EXPECT_EQ(std::any_cast<integer_pair>(call(std::any(integer(3)), std::any(integer(-4)))),
              (integer_pair{.first = integer(3), .second = integer(-4)}));
}
