#include <cstddef>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/annealing_searcher.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockSchedule {
    MOCK_METHOD(void, schedule, (size_t));
};
struct MockSearchModel {
    MOCK_METHOD(void, search_model, (const function_definition&, size_t));
};

struct AnnealingSearcherTest : public ::testing::Test {
    NiceMock<MockSchedule> schedule;
    NiceMock<MockSearchModel> search_model;
    annealing_searcher<NiceMock<MockSchedule>, NiceMock<MockSearchModel>> sut{schedule, search_model};

    function_definition model{.name = "model", .parameter_count = 1, .callable = {}, .expression = nullptr};
};

}

TEST_F(AnnealingSearcherTest, EachMoveIsScheduledThenSearchedAloneInOrder) {
    InSequence order;
    EXPECT_CALL(schedule, schedule(0));
    EXPECT_CALL(search_model, search_model(Ref(model), 1));
    EXPECT_CALL(schedule, schedule(1));
    EXPECT_CALL(search_model, search_model(Ref(model), 1));
    EXPECT_CALL(schedule, schedule(2));
    EXPECT_CALL(search_model, search_model(Ref(model), 1));
    sut.search_model(model, 3);
}

TEST_F(AnnealingSearcherTest, TheMoveCountContinuesAcrossCalls) {
    InSequence order;
    EXPECT_CALL(schedule, schedule(0));
    EXPECT_CALL(schedule, schedule(1));
    EXPECT_CALL(schedule, schedule(2));
    EXPECT_CALL(schedule, schedule(3));
    EXPECT_CALL(schedule, schedule(4));
    sut.search_model(model, 2);
    sut.search_model(model, 3);
}

TEST_F(AnnealingSearcherTest, ASearchOfNoIterationsDoesNothing) {
    EXPECT_CALL(schedule, schedule(_)).Times(0);
    EXPECT_CALL(search_model, search_model(_, _)).Times(0);
    sut.search_model(model, 0);
}

TEST_F(AnnealingSearcherTest, ASearchOfNoIterationsCountsNoMove) {
    EXPECT_CALL(schedule, schedule(0));
    sut.search_model(model, 0);
    sut.search_model(model, 1);
}

TEST_F(AnnealingSearcherTest, TheSearchIsAskedForOneMoveAsOftenAsTheIterations) {
    EXPECT_CALL(search_model, search_model(Ref(model), 1)).Times(4);
    sut.search_model(model, 4);
}
