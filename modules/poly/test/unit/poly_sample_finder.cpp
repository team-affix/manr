#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_sample_finder.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};

constexpr uint32_t k_point = 1;
constexpr uint32_t k_other = 2;

struct PolySampleFinderTest : ::testing::Test {
    PolySampleFinderTest() {
        ON_CALL(find_literal_value, find_value(_)).WillByDefault(Return(std::nullopt));
        ON_CALL(find_literal_value, find_value(&two)).WillByDefault(Return(integer(2)));
        ON_CALL(find_literal_value, find_value(&three)).WillByDefault(Return(integer(3)));
        ON_CALL(find_literal_value, find_value(&seven)).WillByDefault(Return(integer(7)));
    }

    expr two{.content = expr::functor{.id = 10, .args = {}}};
    expr three{.content = expr::functor{.id = 11, .args = {}}};
    expr seven{.content = expr::functor{.id = 12, .args = {}}};
    expr hole{.content = expr::var{.index = 0}};
    expr pair{.content = expr::functor{.id = k_point, .args = {&two, &three}}};
    expr single{.content = expr::functor{.id = k_point, .args = {&two}}};
    expr other{.content = expr::functor{.id = k_other, .args = {&two, &three}}};
    expr holed{.content = expr::functor{.id = k_point, .args = {&two, &hole}}};
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    poly_sample_finder<MockFindLiteralValue> finder{find_literal_value, k_point, 2};
};

}

TEST_F(PolySampleFinderTest, APointOfLiteralsWithALiteralOutputIsASample) {
    const std::vector<poly_sample> samples = finder.find_samples({pw_data_point{.input = &pair, .output = &seven}});
    const std::vector<poly_sample> expected{poly_sample{.inputs = {integer(2), integer(3)}, .output = integer(7)}};
    EXPECT_EQ(samples, expected);
}

TEST_F(PolySampleFinderTest, PointsOfAnotherShapeAreSkipped) {
    EXPECT_TRUE(finder.find_samples({pw_data_point{.input = &single, .output = &seven},
                                     pw_data_point{.input = &other, .output = &seven},
                                     pw_data_point{.input = &two, .output = &seven}}).empty());
}

TEST_F(PolySampleFinderTest, PointsWithAHoleInTheInputOrOutputAreSkipped) {
    EXPECT_TRUE(finder.find_samples({pw_data_point{.input = &holed, .output = &seven},
                                     pw_data_point{.input = &pair, .output = &hole}}).empty());
}
