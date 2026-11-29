#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/mcts_simulator.hpp"

using ::testing::_;
using ::testing::DoubleEq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

struct MockDetect {
    MOCK_METHOD(void, detect, (const expr*, (std::vector<rewrite>&)));
};

struct MockMeasureCost {
    MOCK_METHOD(size_t, measure_cost, (const expr*));
};

struct MockChoose {
    MOCK_METHOD(size_t, choose, ((const std::vector<size_t>&), (const std::vector<size_t>&)));
};

struct MockSetValue {
    MOCK_METHOD(void, set_value, (double));
};

struct MockTerminate {
    MOCK_METHOD(void, terminate, ());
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

struct MockSteps {
    MOCK_METHOD(size_t, steps, (), (const));
};

struct MockRewrite {
    MOCK_METHOD(const expr*, apply, ());
};

using simulator_t = mcts_simulator<MockDetect, MockMeasureCost, MockChoose, MockSetValue, MockTerminate,
                                   MockBestCost, MockSetBest, MockReached, MockSetParent, MockCountStep, MockSteps>;

struct MctsSimulatorTest : ::testing::Test {
    expr_pool pool{};
    const expr* start = pool.make_functor(0, {});
    const expr* small = pool.make_functor(1, {});
    const expr* large = pool.make_functor(2, {});
    NiceMock<MockDetect> detect;
    NiceMock<MockMeasureCost> measure_cost;
    NiceMock<MockChoose> choose;
    NiceMock<MockSetValue> set_value;
    NiceMock<MockTerminate> terminate;
    NiceMock<MockBestCost> best_cost;
    NiceMock<MockSetBest> set_best;
    NiceMock<MockReached> reached;
    NiceMock<MockSetParent> set_parent;
    NiceMock<MockCountStep> count_step;
    NiceMock<MockSteps> steps;

    void SetUp() override {
        ON_CALL(measure_cost, measure_cost(start)).WillByDefault(Return(10));
        ON_CALL(measure_cost, measure_cost(small)).WillByDefault(Return(4));
        ON_CALL(measure_cost, measure_cost(large)).WillByDefault(Return(8));
        ON_CALL(best_cost, best_cost()).WillByDefault(Return(10));
    }

    void detect_from(const expr* from, std::vector<rewrite> rewrites) {
        ON_CALL(detect, detect(from, _)).WillByDefault([rewrites](const expr*, std::vector<rewrite>& o) {
            o.insert(o.end(), rewrites.begin(), rewrites.end());
        });
    }

    simulator_t make_simulator(size_t probing_depth, size_t max_simulations) {
        return {detect, measure_cost, choose, set_value, terminate, best_cost, set_best, reached, set_parent,
                count_step, steps, start, probing_depth, max_simulations};
    }
};

}

TEST_F(MctsSimulatorTest, TheInitialExpressionIsRecordedAsTheBestWithNoParent) {
    EXPECT_CALL(set_parent, set_parent(start, nullptr));
    EXPECT_CALL(set_best, set_best(start, 10u));
    make_simulator(3, 1);
}

TEST_F(MctsSimulatorTest, ASimulationIsRewardedByTheSmallestCostItReachedNotTheOneItEndedOn) {
    detect_from(start, {[result = small]() { return result; }});
    detect_from(small, {[result = large]() { return result; }});
    ON_CALL(choose, choose(_, _)).WillByDefault(Return(0));
    simulator_t simulator = make_simulator(100, 1);
    EXPECT_CALL(best_cost, best_cost()).WillOnce(Return(10)).WillRepeatedly(Return(4));
    EXPECT_CALL(set_best, set_best(small, 4u));
    EXPECT_CALL(set_best, set_best(large, _)).Times(0);
    InSequence order;
    EXPECT_CALL(set_value, set_value(DoubleEq(0.6)));
    EXPECT_CALL(terminate, terminate());
    EXPECT_CALL(count_step, count_step());
    ASSERT_TRUE(simulator.simulate());
}

TEST_F(MctsSimulatorTest, AnExpressionIsRecordedWithTheExpressionItWasFirstReachedFrom) {
    detect_from(start, {[result = small]() { return result; }});
    detect_from(small, {[result = large]() { return result; }});
    ON_CALL(choose, choose(_, _)).WillByDefault(Return(0));
    ON_CALL(reached, reached(large)).WillByDefault(Return(true));
    simulator_t simulator = make_simulator(2, 1);
    EXPECT_CALL(set_parent, set_parent(small, start));
    EXPECT_CALL(set_parent, set_parent(large, _)).Times(0);
    ASSERT_TRUE(simulator.simulate());
}

TEST_F(MctsSimulatorTest, OnlyTheChosenRewriteIsPerformed) {
    MockRewrite skipped;
    MockRewrite chosen;
    detect_from(start, {[&skipped]() { return skipped.apply(); }, [&chosen]() { return chosen.apply(); }});
    EXPECT_CALL(choose, choose(std::vector<size_t>{0, 1}, std::vector<size_t>{0, 1})).WillOnce(Return(1));
    EXPECT_CALL(chosen, apply()).WillOnce(Return(small));
    EXPECT_CALL(skipped, apply()).Times(0);
    simulator_t simulator = make_simulator(1, 1);
    EXPECT_CALL(set_best, set_best(small, 4u));
    ASSERT_TRUE(simulator.simulate());
}

TEST_F(MctsSimulatorTest, ARewriteThatFailsBreaksTheContract) {
    detect_from(start, {[result = nullptr]() { return result; }});
    ON_CALL(choose, choose(_, _)).WillByDefault(Return(0));
    simulator_t simulator = make_simulator(3, 1);
    EXPECT_THROW(simulator.simulate(), std::logic_error);
}

TEST_F(MctsSimulatorTest, ASimulationStopsAtAnExpressionWithNoRewrites) {
    simulator_t simulator = make_simulator(3, 1);
    EXPECT_CALL(choose, choose(_, _)).Times(0);
    ASSERT_TRUE(simulator.simulate());
}

TEST_F(MctsSimulatorTest, TheSearchEndsOnceItsSimulationsAreSpent) {
    simulator_t simulator = make_simulator(3, 2);
    ON_CALL(steps, steps()).WillByDefault(Return(2));
    EXPECT_CALL(detect, detect(_, _)).Times(0);
    EXPECT_FALSE(simulator.simulate());
}
