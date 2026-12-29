#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/backtracking_runner.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockKeepCheckpoint {
    MOCK_METHOD(void, keep_checkpoint, (const function_definition&));
};
struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetCheckpointCount {
    MOCK_METHOD(size_t, get_checkpoint_count, (), (const));
};
struct MockGetCheckpoint {
    MOCK_METHOD(const checkpoint&, get_checkpoint, (size_t), (const));
};
struct MockChooseOdds {
    MOCK_METHOD(size_t, choose_odds, (const std::vector<size_t>&));
};
struct MockRestoreCheckpoint {
    MOCK_METHOD(void, restore_checkpoint, (const function_definition&, const function_definition&));
};
struct MockRefreshVocabulary {
    MOCK_METHOD(void, refresh_vocabulary, ());
};
struct MockPerturbModel {
    MOCK_METHOD(bool, perturb_model, (expression&));
};
struct MockRecordModel {
    MOCK_METHOD(void, record_model, (const function_definition&));
};

using runner_t = backtracking_runner<NiceMock<MockKeepCheckpoint>, NiceMock<MockGetNodeCount>,
                                     NiceMock<MockGetCheckpointCount>, NiceMock<MockGetCheckpoint>,
                                     NiceMock<MockChooseOdds>, NiceMock<MockRestoreCheckpoint>,
                                     NiceMock<MockRefreshVocabulary>, NiceMock<MockPerturbModel>,
                                     NiceMock<MockRecordModel>>;

// A checkpoint is offered every 3 moves, and going back is as likely as going on when the model is 10 nodes larger
// than a checkpoint. The model has 110 nodes; two checkpoints are kept, of 100 and of 200 nodes. By default the search
// goes on.
struct BacktrackingRunnerTest : public ::testing::Test {
    NiceMock<MockKeepCheckpoint> keep_checkpoint;
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetCheckpointCount> get_checkpoint_count;
    NiceMock<MockGetCheckpoint> get_checkpoint;
    NiceMock<MockChooseOdds> choose_odds;
    NiceMock<MockRestoreCheckpoint> restore_checkpoint;
    NiceMock<MockRefreshVocabulary> refresh_vocabulary;
    NiceMock<MockPerturbModel> perturb_model;
    NiceMock<MockRecordModel> record_model;
    runner_t sut{keep_checkpoint, get_node_count,     get_checkpoint_count, get_checkpoint, choose_odds,
                 restore_checkpoint, refresh_vocabulary, perturb_model,        record_model,   3,
                 10};

    function_definition model{.name = "model", .parameter_count = 1, .callable = {},
                              .expression = std::make_shared<expression>(
                                  expression{.parameter_count = 1, .roots = {}, .nodes = {}})};
    std::shared_ptr<const function_definition> small = std::make_shared<const function_definition>(
        function_definition{.name = "small", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> large = std::make_shared<const function_definition>(
        function_definition{.name = "large", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::vector<checkpoint> kept{checkpoint{.model = small, .size = 100}, checkpoint{.model = large, .size = 200}};

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(110));
        ON_CALL(get_checkpoint_count, get_checkpoint_count()).WillByDefault(Return(2));
        ON_CALL(get_checkpoint, get_checkpoint(0)).WillByDefault(ReturnRef(kept[0]));
        ON_CALL(get_checkpoint, get_checkpoint(1)).WillByDefault(ReturnRef(kept[1]));
        ON_CALL(choose_odds, choose_odds(_)).WillByDefault(Return(0));
    }
};

}

TEST_F(BacktrackingRunnerTest, NoMovesAskedForDoNothing) {
    EXPECT_CALL(keep_checkpoint, keep_checkpoint(_)).Times(0);
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(0);
    EXPECT_CALL(perturb_model, perturb_model(_)).Times(0);
    sut.run_moves(model, 0);
}

TEST_F(BacktrackingRunnerTest, GoingOnRefreshesTheVocabularyThenMovesTheModelThenRecordsIt) {
    InSequence order;
    EXPECT_CALL(refresh_vocabulary, refresh_vocabulary());
    EXPECT_CALL(perturb_model, perturb_model(Ref(*model.expression)));
    EXPECT_CALL(record_model, record_model(Ref(model)));
    EXPECT_CALL(restore_checkpoint, restore_checkpoint(_, _)).Times(0);
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, ACheckpointAsMuchSmallerAsTheToleranceIsAsLikelyAsGoingOnAndALargerOneIsNoOption) {
    EXPECT_CALL(choose_odds, choose_odds(std::vector<size_t>{1000, 1000, 0})).WillOnce(Return(0));
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, GoingBackIsLikelierByTheNodesTheModelHasGrownOverTheCheckpointWhateverItsSize) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(250));
    EXPECT_CALL(choose_odds, choose_odds(std::vector<size_t>{1000, 15000, 5000})).WillOnce(Return(0));
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, AModelNoLargerThanAnyCheckpointCanOnlyGoOn) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(100));
    EXPECT_CALL(choose_odds, choose_odds(std::vector<size_t>{1000, 0, 0})).WillOnce(Return(0));
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, WithNoCheckpointsGoingOnIsTheOnlyWay) {
    ON_CALL(get_checkpoint_count, get_checkpoint_count()).WillByDefault(Return(0));
    EXPECT_CALL(choose_odds, choose_odds(std::vector<size_t>{1000})).WillOnce(Return(0));
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, GoingBackRestoresTheCheckpointChosenThenRecordsTheModelWithoutMovingIt) {
    EXPECT_CALL(choose_odds, choose_odds(_)).WillOnce(Return(1));
    EXPECT_CALL(refresh_vocabulary, refresh_vocabulary()).Times(0);
    EXPECT_CALL(perturb_model, perturb_model(_)).Times(0);
    InSequence order;
    EXPECT_CALL(restore_checkpoint, restore_checkpoint(Ref(model), Ref(*small)));
    EXPECT_CALL(record_model, record_model(Ref(model)));
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, TheModelIsOfferedAsACheckpointBeforeTheFirstMoveAndEveryIntervalAfter) {
    EXPECT_CALL(keep_checkpoint, keep_checkpoint(Ref(model))).Times(3);
    sut.run_moves(model, 7);
}

TEST_F(BacktrackingRunnerTest, TheCheckpointIsOfferedBeforeTheChoiceOfItsMove) {
    InSequence order;
    EXPECT_CALL(keep_checkpoint, keep_checkpoint(Ref(model)));
    EXPECT_CALL(choose_odds, choose_odds(_)).WillOnce(Return(0));
    sut.run_moves(model, 1);
}

TEST_F(BacktrackingRunnerTest, MovesMadeAPieceAtATimeOfferTheSameCheckpointsAsAllAtOnce) {
    EXPECT_CALL(keep_checkpoint, keep_checkpoint(Ref(model))).Times(3);
    for (size_t made = 0; made < 7; ++made)
        sut.run_moves(model, 1);
}

#ifdef DEBUG
TEST_F(BacktrackingRunnerTest, AnIntervalOfNoMovesIsRejected) {
    runner_t never{keep_checkpoint, get_node_count,     get_checkpoint_count, get_checkpoint, choose_odds,
                   restore_checkpoint, refresh_vocabulary, perturb_model,        record_model,   0,
                   10};
    EXPECT_THROW(never.run_moves(model, 1), std::logic_error);
}

TEST_F(BacktrackingRunnerTest, NoToleranceIsRejected) {
    runner_t strict{keep_checkpoint, get_node_count,     get_checkpoint_count, get_checkpoint, choose_odds,
                    restore_checkpoint, refresh_vocabulary, perturb_model,        record_model,   3,
                    0};
    EXPECT_THROW(strict.run_moves(model, 1), std::logic_error);
}
#endif
