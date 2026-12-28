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

// The best so far has 10 nodes.
struct BestModelRecorderTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetBestSize> get_best_size;
    NiceMock<MockSetBest> set_best;
    NiceMock<MockPrintModel> print_model;
    best_model_recorder<NiceMock<MockGetNodeCount>, NiceMock<MockGetBestSize>, NiceMock<MockSetBest>,
                        NiceMock<MockPrintModel>>
        sut{get_node_count, get_best_size, set_best, print_model};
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

TEST_F(BestModelRecorderTest, AModelNoSmallerIsNotPrinted) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(10));
    EXPECT_CALL(print_model, print_model(_)).Times(0);
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(0);
    sut.record_model(model);
}
