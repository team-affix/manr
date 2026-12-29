#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/checkpoint_keeper.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetCheckpointCount {
    MOCK_METHOD(size_t, get_checkpoint_count, (), (const));
};
struct MockGetCheckpoint {
    MOCK_METHOD(const checkpoint&, get_checkpoint, (size_t), (const));
};
struct MockCopyModel {
    MOCK_METHOD(std::shared_ptr<const function_definition>, copy_model, (const function_definition&));
};
struct MockAddCheckpoint {
    MOCK_METHOD(void, add_checkpoint, (checkpoint));
};
struct MockSetCheckpoint {
    MOCK_METHOD(void, set_checkpoint, (size_t, checkpoint));
};

using keeper_t = checkpoint_keeper<NiceMock<MockGetNodeCount>, NiceMock<MockGetCheckpointCount>,
                                   NiceMock<MockGetCheckpoint>, NiceMock<MockCopyModel>,
                                   NiceMock<MockAddCheckpoint>, NiceMock<MockSetCheckpoint>>;

// Three checkpoints may be kept. The model has 20 nodes and is copied as `copied`.
struct CheckpointKeeperTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetCheckpointCount> get_checkpoint_count;
    NiceMock<MockGetCheckpoint> get_checkpoint;
    NiceMock<MockCopyModel> copy_model;
    NiceMock<MockAddCheckpoint> add_checkpoint;
    NiceMock<MockSetCheckpoint> set_checkpoint;
    keeper_t sut{get_node_count, get_checkpoint_count, get_checkpoint, copy_model, add_checkpoint, set_checkpoint, 3};

    function_definition model{.name = "model", .parameter_count = 1, .callable = {},
                              .expression = std::make_shared<expression>(
                                  expression{.parameter_count = 1, .roots = {}, .nodes = {}})};
    std::shared_ptr<const function_definition> copied = std::make_shared<const function_definition>(
        function_definition{.name = "copied", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::vector<checkpoint> kept;

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(20));
        ON_CALL(copy_model, copy_model(Ref(model))).WillByDefault(Return(copied));
    }
    // Keeps checkpoints of these sizes already.
    void keep(std::vector<size_t> sizes) {
        for (const size_t size : sizes)
            kept.push_back(checkpoint{.model = nullptr, .size = size});
        ON_CALL(get_checkpoint_count, get_checkpoint_count()).WillByDefault(Return(kept.size()));
        for (size_t index = 0; index < kept.size(); ++index)
            ON_CALL(get_checkpoint, get_checkpoint(index)).WillByDefault(ReturnRef(kept[index]));
    }
};

}

TEST_F(CheckpointKeeperTest, TheFirstModelIsAddedAsACopyWithItsSize) {
    EXPECT_CALL(add_checkpoint, add_checkpoint(checkpoint{.model = copied, .size = 20}));
    EXPECT_CALL(set_checkpoint, set_checkpoint(_, _)).Times(0);
    sut.keep_checkpoint(model);
}

TEST_F(CheckpointKeeperTest, WhileThereIsRoomAModelIsAddedEvenIfItIsTheLargest) {
    keep({10, 15});
    EXPECT_CALL(add_checkpoint, add_checkpoint(checkpoint{.model = copied, .size = 20}));
    EXPECT_CALL(set_checkpoint, set_checkpoint(_, _)).Times(0);
    sut.keep_checkpoint(model);
}

TEST_F(CheckpointKeeperTest, AModelOfASizeAlreadyKeptIsNotKeptAgainNorCopied) {
    keep({10, 20});
    EXPECT_CALL(copy_model, copy_model(_)).Times(0);
    EXPECT_CALL(add_checkpoint, add_checkpoint(_)).Times(0);
    EXPECT_CALL(set_checkpoint, set_checkpoint(_, _)).Times(0);
    sut.keep_checkpoint(model);
}

TEST_F(CheckpointKeeperTest, WithNoRoomASmallerModelTakesThePlaceOfTheLargestCheckpoint) {
    keep({25, 40, 30});
    EXPECT_CALL(add_checkpoint, add_checkpoint(_)).Times(0);
    EXPECT_CALL(set_checkpoint, set_checkpoint(1, checkpoint{.model = copied, .size = 20}));
    sut.keep_checkpoint(model);
}

TEST_F(CheckpointKeeperTest, OfSeveralLargestCheckpointsTheFirstIsReplaced) {
    keep({40, 25, 40});
    EXPECT_CALL(set_checkpoint, set_checkpoint(0, checkpoint{.model = copied, .size = 20}));
    sut.keep_checkpoint(model);
}

TEST_F(CheckpointKeeperTest, WithNoRoomAModelLargerThanEveryCheckpointIsNotKeptNorCopied) {
    keep({10, 15, 12});
    EXPECT_CALL(copy_model, copy_model(_)).Times(0);
    EXPECT_CALL(add_checkpoint, add_checkpoint(_)).Times(0);
    EXPECT_CALL(set_checkpoint, set_checkpoint(_, _)).Times(0);
    sut.keep_checkpoint(model);
}

#ifdef DEBUG
TEST_F(CheckpointKeeperTest, KeepingNoCheckpointsIsRejected) {
    keeper_t none{get_node_count, get_checkpoint_count, get_checkpoint, copy_model, add_checkpoint, set_checkpoint, 0};
    EXPECT_THROW(none.keep_checkpoint(model), std::logic_error);
}
#endif
