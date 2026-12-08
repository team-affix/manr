#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_first_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_pair.hpp"

namespace {

struct IntegerFirstCallableTest : public ::testing::Test {
    integer_first_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any argument0) {
        const std::any arguments[] = {std::move(argument0)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(IntegerFirstCallableTest, GivesThePairsFirstInteger) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer_pair{.first = integer(3), .second = integer(-4)}))),
              integer(3));
}
