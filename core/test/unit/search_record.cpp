#include <gtest/gtest.h>
#include "infrastructure/search_record.hpp"

namespace {

struct SearchRecordTest : ::testing::Test {
    search_record record{};
    expr start{expr::functor{0, {}}};
    expr next{expr::functor{1, {}}};
};

}

TEST_F(SearchRecordTest, TheBestIsWhatWasLastSet) {
    record.set_best(&start, 10);
    record.set_best(&next, 4);
    EXPECT_EQ(record.best(), &next);
    EXPECT_EQ(record.best_cost(), 4u);
}

TEST_F(SearchRecordTest, AnExpressionIsReachedOnceItHasAParent) {
    EXPECT_FALSE(record.reached(&next));
    record.set_parent(&start, nullptr);
    record.set_parent(&next, &start);
    EXPECT_TRUE(record.reached(&next));
    EXPECT_EQ(record.parent(&next), &start);
    EXPECT_EQ(record.parent(&start), nullptr);
}

TEST_F(SearchRecordTest, TheFirstParentIsKept) {
    record.set_parent(&next, &start);
    record.set_parent(&next, nullptr);
    EXPECT_EQ(record.parent(&next), &start);
}

TEST_F(SearchRecordTest, StepsAreCounted) {
    record.count_step();
    record.count_step();
    EXPECT_EQ(record.steps(), 2u);
}
