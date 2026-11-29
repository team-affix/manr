#include <gtest/gtest.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"

namespace {

struct ExprCostMeasurerTest : ::testing::Test {
    expr_pool pool{};
    expr_cost_measurer cost_measurer{};
};

}

TEST_F(ExprCostMeasurerTest, ALeafCostsOne) {
    EXPECT_EQ(cost_measurer.measure_cost(pool.make_var(0)), 1u);
    EXPECT_EQ(cost_measurer.measure_cost(pool.make_functor(0, {})), 1u);
}

TEST_F(ExprCostMeasurerTest, ASharedSubtermCountsOncePerOccurrence) {
    const expr* leaf = pool.make_functor(0, {});
    const expr* pair = pool.make_functor(1, {leaf, leaf});
    EXPECT_EQ(cost_measurer.measure_cost(pool.make_functor(2, {pair, pair})), 7u);
}
