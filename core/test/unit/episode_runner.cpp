#include <memory>
#include <stdexcept>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/episode_runner.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::Expectation;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockRestoreModel {
    MOCK_METHOD(void, restore_model, (const function_definition&));
};
struct MockRefreshVocabulary {
    MOCK_METHOD(void, refresh_vocabulary, ());
};
struct MockPerturbModel {
    MOCK_METHOD(bool, perturb_model, (expression&));
};
struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockAddSize {
    MOCK_METHOD(void, add_size, (size_t));
};
struct MockRecordModel {
    MOCK_METHOD(void, record_model, (const function_definition&));
};
struct MockEndEpisode {
    MOCK_METHOD(void, end_episode, ());
};

using runner_t = episode_runner<NiceMock<MockRestoreModel>, NiceMock<MockRefreshVocabulary>,
                                NiceMock<MockPerturbModel>, NiceMock<MockGetNodeCount>, NiceMock<MockAddSize>,
                                NiceMock<MockRecordModel>, NiceMock<MockEndEpisode>>;

// Episodes allow 2 moves more every 3 episodes, 2 at first.
struct EpisodeRunnerTest : public ::testing::Test {
    NiceMock<MockRestoreModel> restore_model;
    NiceMock<MockRefreshVocabulary> refresh_vocabulary;
    NiceMock<MockPerturbModel> perturb_model;
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockAddSize> add_size;
    NiceMock<MockRecordModel> record_model;
    NiceMock<MockEndEpisode> end_episode;
    runner_t sut{restore_model, refresh_vocabulary, perturb_model, get_node_count, add_size, record_model,
                 end_episode,   2,                  3};
    function_definition model{.name = "model", .parameter_count = 1, .callable = {},
                              .expression = std::make_shared<expression>(
                                  expression{.parameter_count = 1, .roots = {}, .nodes = {}})};
};

}

TEST_F(EpisodeRunnerTest, TheModelIsRestoredThenMovedTheMovesAllowedThenTheEpisodeEnds) {
    EXPECT_CALL(get_node_count, get_node_count()).WillOnce(Return(9)).WillOnce(Return(7)).WillOnce(Return(8));
    InSequence order;
    EXPECT_CALL(restore_model, restore_model(Ref(model)));
    EXPECT_CALL(add_size, add_size(9));
    EXPECT_CALL(record_model, record_model(Ref(model)));
    EXPECT_CALL(refresh_vocabulary, refresh_vocabulary());
    EXPECT_CALL(perturb_model, perturb_model(Ref(*model.expression)));
    EXPECT_CALL(add_size, add_size(7));
    EXPECT_CALL(record_model, record_model(Ref(model)));
    EXPECT_CALL(refresh_vocabulary, refresh_vocabulary());
    EXPECT_CALL(perturb_model, perturb_model(Ref(*model.expression)));
    EXPECT_CALL(add_size, add_size(8));
    EXPECT_CALL(record_model, record_model(Ref(model)));
    EXPECT_CALL(end_episode, end_episode());
    sut.run_moves(model, 2);
}

TEST_F(EpisodeRunnerTest, NoMovesAskedForDoNothing) {
    EXPECT_CALL(restore_model, restore_model(_)).Times(0);
    EXPECT_CALL(perturb_model, perturb_model(_)).Times(0);
    EXPECT_CALL(end_episode, end_episode()).Times(0);
    sut.run_moves(model, 0);
}

TEST_F(EpisodeRunnerTest, MovesThatStopInTheMiddleOfAnEpisodeLeaveItUnderWay) {
    EXPECT_CALL(restore_model, restore_model(Ref(model))).Times(1);
    EXPECT_CALL(perturb_model, perturb_model(_)).Times(1);
    EXPECT_CALL(end_episode, end_episode()).Times(0);
    sut.run_moves(model, 1);
}

TEST_F(EpisodeRunnerTest, TheNextMovesGoOnWithTheEpisodeUnderWayAndEndIt) {
    sut.run_moves(model, 1);
    InSequence order;
    EXPECT_CALL(restore_model, restore_model(_)).Times(0);
    EXPECT_CALL(perturb_model, perturb_model(Ref(*model.expression)));
    EXPECT_CALL(end_episode, end_episode());
    sut.run_moves(model, 1);
}

TEST_F(EpisodeRunnerTest, MovesPastTheEndOfAnEpisodeStartTheNextFromTheRoot) {
    InSequence order;
    EXPECT_CALL(restore_model, restore_model(Ref(model)));
    EXPECT_CALL(perturb_model, perturb_model(_)).Times(2);
    EXPECT_CALL(end_episode, end_episode());
    EXPECT_CALL(restore_model, restore_model(Ref(model)));
    EXPECT_CALL(perturb_model, perturb_model(_)).Times(1);
    sut.run_moves(model, 3);
}

TEST_F(EpisodeRunnerTest, EpisodesGrowByTheIncrementEveryFewEpisodes) {
    EXPECT_CALL(restore_model, restore_model(_)).Times(7);
    EXPECT_CALL(end_episode, end_episode()).Times(7);
    sut.run_moves(model, 2 + 2 + 2 + 4 + 4 + 4 + 6);
}

TEST_F(EpisodeRunnerTest, MovesMadeAPieceAtATimeMakeTheSameEpisodesAsAllAtOnce) {
    EXPECT_CALL(restore_model, restore_model(_)).Times(7);
    EXPECT_CALL(end_episode, end_episode()).Times(7);
    for (size_t made = 0; made < 2 + 2 + 2 + 4 + 4 + 4 + 6; ++made)
        sut.run_moves(model, 1);
}

#ifdef DEBUG
TEST_F(EpisodeRunnerTest, AnEpisodeOfNoMovesIsRejected) {
    runner_t empty{restore_model, refresh_vocabulary, perturb_model, get_node_count, add_size, record_model,
                   end_episode,   0,                  3};
    EXPECT_THROW(empty.run_moves(model, 1), std::logic_error);
}
#endif
