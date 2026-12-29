#include <memory>
#include <stdexcept>
#include <gtest/gtest.h>
#include "infrastructure/checkpoint_store.hpp"

namespace {

struct CheckpointStoreTest : public ::testing::Test {
    checkpoint_store sut;
    std::shared_ptr<const function_definition> first = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second = std::make_shared<const function_definition>(
        function_definition{.name = "second", .parameter_count = 1, .callable = {}, .expression = nullptr});
};

}

TEST_F(CheckpointStoreTest, ItStartsWithNoCheckpoints) {
    EXPECT_EQ(sut.get_checkpoint_count(), 0u);
}

TEST_F(CheckpointStoreTest, CheckpointsAddedAreHeldInTheirOrder) {
    sut.add_checkpoint(checkpoint{.model = first, .size = 9});
    sut.add_checkpoint(checkpoint{.model = second, .size = 7});
    ASSERT_EQ(sut.get_checkpoint_count(), 2u);
    EXPECT_EQ(sut.get_checkpoint(0), (checkpoint{.model = first, .size = 9}));
    EXPECT_EQ(sut.get_checkpoint(1), (checkpoint{.model = second, .size = 7}));
}

TEST_F(CheckpointStoreTest, ACheckpointSetTakesThePlaceOfTheOneThere) {
    sut.add_checkpoint(checkpoint{.model = first, .size = 9});
    sut.set_checkpoint(0, checkpoint{.model = second, .size = 7});
    ASSERT_EQ(sut.get_checkpoint_count(), 1u);
    EXPECT_EQ(sut.get_checkpoint(0), (checkpoint{.model = second, .size = 7}));
}

TEST_F(CheckpointStoreTest, ACheckpointThatIsNotThereIsRejected) {
    EXPECT_THROW(sut.get_checkpoint(0), std::out_of_range);
    EXPECT_THROW(sut.set_checkpoint(0, checkpoint{.model = first, .size = 9}), std::out_of_range);
}
