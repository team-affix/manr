#include <memory>
#include <string>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/best_model_recorder.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetBestSize {
    MOCK_METHOD(size_t, get_size, (), (const));
};
struct MockSetBest {
    MOCK_METHOD(void, set_best, (size_t, size_t, std::string));
};
struct MockPrintModel {
    MOCK_METHOD(std::string, print_model, (const function_definition&), (const));
};
struct MockCopyModel {
    MOCK_METHOD(std::shared_ptr<const function_definition>, copy_model, (const function_definition&));
};
struct MockSetModel {
    MOCK_METHOD(void, set_model, (std::shared_ptr<const function_definition>));
};

// The best so far has 10 nodes.
struct BestModelRecorderTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetBestSize> get_best_size;
    NiceMock<MockSetBest> set_best;
    NiceMock<MockPrintModel> print_model;
    NiceMock<MockCopyModel> copy_model;
    NiceMock<MockSetModel> set_model;
    best_model_recorder<NiceMock<MockGetNodeCount>, NiceMock<MockGetBestSize>, NiceMock<MockSetBest>,
                        NiceMock<MockPrintModel>, NiceMock<MockCopyModel>, NiceMock<MockSetModel>>
        sut{get_node_count, get_best_size, set_best, print_model, copy_model, set_model};
    function_definition model{.name = "model", .parameter_count = 1, .callable = {}, .expression = nullptr};

    void SetUp() override {
        ON_CALL(get_best_size, get_size()).WillByDefault(Return(10));
        ON_CALL(print_model, print_model(_)).WillByDefault(Return("printed"));
    }
};

}

TEST_F(BestModelRecorderTest, ASmallerModelIsRecordedPrintedWithHowManyModelsWereShown) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(10));
    sut.record_model(model);
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(9));
    EXPECT_CALL(print_model, print_model(Ref(model))).WillOnce(Return("nine"));
    EXPECT_CALL(set_best, set_best(9, 2, "nine"));
    sut.record_model(model);
}

TEST_F(BestModelRecorderTest, ASmallerModelIsKeptAsideAsACopy) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(9));
    const std::shared_ptr<const function_definition> copied = std::make_shared<const function_definition>(model);
    EXPECT_CALL(copy_model, copy_model(Ref(model))).WillOnce(Return(copied));
    EXPECT_CALL(set_model, set_model(copied));
    sut.record_model(model);
}

TEST_F(BestModelRecorderTest, AModelNoSmallerIsNotPrinted) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(10));
    EXPECT_CALL(print_model, print_model(_)).Times(0);
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(0);
    EXPECT_CALL(copy_model, copy_model(_)).Times(0);
    sut.record_model(model);
}
