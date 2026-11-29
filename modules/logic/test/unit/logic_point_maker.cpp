#include <cstdint>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/logic_point_maker.hpp"
#include "value_objects/integer.hpp"

using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Return;

namespace {

struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};
struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, (const std::vector<const expr*>&)));
};

constexpr uint32_t k_point = 20;

struct LogicPointMakerTest : ::testing::Test {
    LogicPointMakerTest() {
        ON_CALL(make_literal, make_literal(integer(0))).WillByDefault(Return(&zero));
        ON_CALL(make_literal, make_literal(integer(1))).WillByDefault(Return(&one));
    }

    ::testing::NiceMock<MockMakeLiteral> make_literal;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    logic_point_maker<MockMakeLiteral, MockMakeFunctor> maker{make_literal, make_functor, k_point};
    const expr zero{expr::functor{.id = 100, .args = {}}};
    const expr one{expr::functor{.id = 101, .args = {}}};
    const expr point{expr::functor{.id = k_point, .args = {}}};
};

}

TEST_F(LogicPointMakerTest, TheIthCoordinateIsBitIOfTheRow) {
    EXPECT_CALL(make_functor, make_functor(k_point, ElementsAre(&one, &zero, &one))).WillOnce(Return(&point));
    EXPECT_EQ(maker.make_point(0b101, 3), &point);
}

TEST_F(LogicPointMakerTest, BitsPastTheWidthAreLeftOut) {
    EXPECT_CALL(make_functor, make_functor(k_point, ElementsAre(&zero, &one))).WillOnce(Return(&point));
    EXPECT_EQ(maker.make_point(0b110, 2), &point);
}

TEST_F(LogicPointMakerTest, AWidthOfZeroIsAPointOfNoCoordinates) {
    EXPECT_CALL(make_functor, make_functor(k_point, IsEmpty())).WillOnce(Return(&point));
    EXPECT_EQ(maker.make_point(0b1, 0), &point);
}
