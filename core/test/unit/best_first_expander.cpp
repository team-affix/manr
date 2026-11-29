#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/best_first_expander.hpp"
#include "infrastructure/expr_pool.hpp"

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

struct MockDetect {
    MOCK_METHOD(void, detect, (const expr*, (std::vector<rewrite>&)));
};

struct MockMeasureCost {
    MOCK_METHOD(size_t, measure_cost, (const expr*));
};

struct MockBestCost {
    MOCK_METHOD(size_t, best_cost, (), (const));
};

struct MockSetBest {
    MOCK_METHOD(void, set_best, (const expr*, size_t));
};

struct MockReached {
    MOCK_METHOD(bool, reached, (const expr*), (const));
};

struct MockSetParent {
    MOCK_METHOD(void, set_parent, (const expr*, const expr*));
};

struct MockCountStep {
    MOCK_METHOD(void, count_step, ());
};

using expander_t = best_first_expander<MockDetect, MockMeasureCost, MockBestCost, MockSetBest, MockReached,
                                       MockSetParent, MockCountStep>;

struct BestFirstExpanderTest : ::testing::Test {
    expr_pool pool{};
    const expr* start = pool.make_functor(0, {});
    const expr* dear = pool.make_functor(1, {});
    const expr* cheap = pool.make_functor(2, {});
    const expr* after_dear = pool.make_functor(3, {});
    const expr* after_cheap = pool.make_functor(4, {});
    NiceMock<MockDetect> detect;
    NiceMock<MockMeasureCost> measure_cost;
    NiceMock<MockBestCost> best_cost;
    NiceMock<MockSetBest> set_best;
    NiceMock<MockReached> reached;
    NiceMock<MockSetParent> set_parent;
    NiceMock<MockCountStep> count_step;

    void SetUp() override {
        ON_CALL(measure_cost, measure_cost(start)).WillByDefault(Return(10));
        ON_CALL(measure_cost, measure_cost(dear)).WillByDefault(Return(20));
        ON_CALL(measure_cost, measure_cost(cheap)).WillByDefault(Return(5));
        ON_CALL(measure_cost, measure_cost(after_dear)).WillByDefault(Return(1));
        ON_CALL(measure_cost, measure_cost(after_cheap)).WillByDefault(Return(2));
        ON_CALL(best_cost, best_cost()).WillByDefault(Return(10));
    }

    void detect_from(const expr* from, std::vector<rewrite> rewrites) {
        ON_CALL(detect, detect(from, _)).WillByDefault([rewrites](const expr*, std::vector<rewrite>& o) {
            o.insert(o.end(), rewrites.begin(), rewrites.end());
        });
    }

    expander_t make_expander(size_t frontier_capacity) {
        return {detect, measure_cost, best_cost, set_best, reached, set_parent, count_step, start, frontier_capacity};
    }
};

}

TEST_F(BestFirstExpanderTest, TheInitialExpressionIsRecordedAsTheBestWithNoParent) {
    EXPECT_CALL(set_parent, set_parent(start, nullptr));
    EXPECT_CALL(set_best, set_best(start, 10u));
    expander_t expander = make_expander(8);
    EXPECT_TRUE(expander.expand());
    EXPECT_FALSE(expander.expand());
}

TEST_F(BestFirstExpanderTest, EveryRewriteOfTheExpandedExpressionIsCostedAndCountedInOneStep) {
    detect_from(start, {[result = dear]() { return result; }, [result = cheap]() { return result; }});
    expander_t expander = make_expander(8);
    EXPECT_CALL(count_step, count_step()).Times(2);
    EXPECT_CALL(set_parent, set_parent(dear, start));
    EXPECT_CALL(set_parent, set_parent(cheap, start));
    EXPECT_CALL(set_best, set_best(cheap, 5u));
    EXPECT_CALL(set_best, set_best(dear, _)).Times(0);
    ASSERT_TRUE(expander.expand());
}

TEST_F(BestFirstExpanderTest, TheCheapestReachedExpressionIsExpandedFirst) {
    detect_from(start, {[result = dear]() { return result; }, [result = cheap]() { return result; }});
    detect_from(dear, {[result = after_dear]() { return result; }});
    detect_from(cheap, {[result = after_cheap]() { return result; }});
    expander_t expander = make_expander(8);
    EXPECT_CALL(detect, detect(start, _));
    EXPECT_CALL(detect, detect(cheap, _));
    EXPECT_CALL(detect, detect(dear, _)).Times(0);
    for (int expansion = 0; expansion < 2; ++expansion)
        ASSERT_TRUE(expander.expand());
}

TEST_F(BestFirstExpanderTest, AnExpressionReachedBeforeIsNotQueuedAgain) {
    detect_from(start, {[result = cheap]() { return result; }});
    ON_CALL(reached, reached(cheap)).WillByDefault(Return(true));
    expander_t expander = make_expander(8);
    EXPECT_CALL(count_step, count_step());
    EXPECT_CALL(set_parent, set_parent(cheap, _)).Times(0);
    EXPECT_CALL(detect, detect(_, _)).Times(AnyNumber());
    EXPECT_CALL(detect, detect(cheap, _)).Times(0);
    while (expander.expand()) {}
}

TEST_F(BestFirstExpanderTest, ARewriteThatFailsBreaksTheContract) {
    detect_from(start, {[result = nullptr]() { return result; }});
    expander_t expander = make_expander(8);
    EXPECT_THROW(expander.expand(), std::logic_error);
}

TEST_F(BestFirstExpanderTest, OverCapacityTheMostExpensiveExpressionIsEvicted) {
    detect_from(start, {[result = dear]() { return result; }, [result = cheap]() { return result; }});
    expander_t expander = make_expander(1);
    EXPECT_CALL(detect, detect(_, _)).Times(AnyNumber());
    EXPECT_CALL(detect, detect(dear, _)).Times(0);
    while (expander.expand()) {}
}
