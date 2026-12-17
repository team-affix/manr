#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_model_searcher.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockIndexModel {
    MOCK_METHOD(void, index_model, (expression&));
};
struct MockSetDefinitions {
    MOCK_METHOD(void, set_definitions, (definitions_t));
};
struct MockGetHelpers {
    MOCK_METHOD(const definitions_t&, get_helpers, (), (const));
};
struct MockPerturbSynthesis {
    MOCK_METHOD(bool, perturb_synthesis, (expression&));
};
struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockPrintModel {
    MOCK_METHOD(std::string, print_model, (const function_definition&));
};
struct MockGetBestSize {
    MOCK_METHOD(size_t, get_size, (), (const));
};
struct MockSetBest {
    MOCK_METHOD(void, set_best, (size_t, size_t, std::string));
};

// The primitives are `not` and `and`; the store lists `helpers` (the one helper `helper`) and `size` nodes. The best
// store is played by `best_size`, which `set_best` lowers; the model prints as "printed".
struct DagModelSearcherTest : public ::testing::Test {
    NiceMock<MockIndexModel> index_model;
    NiceMock<MockSetDefinitions> set_definitions;
    NiceMock<MockGetHelpers> get_helpers;
    NiceMock<MockPerturbSynthesis> perturb_synthesis;
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockPrintModel> print_model;
    NiceMock<MockGetBestSize> get_best_size;
    NiceMock<MockSetBest> set_best;

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> syntax =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {1}, .nodes = {}});
    function_definition model{.name = "model", .parameter_count = 2, .callable = {}, .expression = syntax};
    definitions_t helpers{helper};
    size_t best_size;
    size_t size;

    dag_model_searcher<NiceMock<MockIndexModel>, NiceMock<MockSetDefinitions>, NiceMock<MockGetHelpers>,
                       NiceMock<MockPerturbSynthesis>, NiceMock<MockGetNodeCount>, NiceMock<MockPrintModel>,
                       NiceMock<MockGetBestSize>, NiceMock<MockSetBest>>
        sut{index_model,    set_definitions, get_helpers,   perturb_synthesis,
            get_node_count, print_model,     get_best_size, set_best,
            definitions_t{not_definition, and_definition}};

    void SetUp() override {
        best_size = std::numeric_limits<size_t>::max();
        size = 10;
        ON_CALL(get_helpers, get_helpers()).WillByDefault(ReturnRef(helpers));
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return size; });
        ON_CALL(print_model, print_model(_)).WillByDefault(Return("printed"));
        ON_CALL(get_best_size, get_size()).WillByDefault([this]() { return best_size; });
        ON_CALL(set_best, set_best(_, _, _)).WillByDefault([this](size_t recorded, size_t, std::string) {
            best_size = recorded;
        });
    }
};

}

TEST_F(DagModelSearcherTest, TheFirstSearchIndexesTheModelThenRecordsItBeforeAnyMove) {
    InSequence order;
    EXPECT_CALL(index_model, index_model(Ref(*syntax)));
    EXPECT_CALL(get_node_count, get_node_count()).WillOnce(Return(7));
    EXPECT_CALL(print_model, print_model(Ref(model))).WillOnce(Return("start"));
    EXPECT_CALL(set_best, set_best(7, 0, std::string("start")));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(0);
    sut.search_model(model, 0);
}

TEST_F(DagModelSearcherTest, TheModelIsIndexedAndItsStartRecordedOnceAcrossSearches) {
    EXPECT_CALL(index_model, index_model(_)).Times(1);
    EXPECT_CALL(get_node_count, get_node_count()).Times(3);
    sut.search_model(model, 1);
    sut.search_model(model, 1);
}

TEST_F(DagModelSearcherTest, EachIterationSetsThePrimitivesThenTheHelpersThenReplacesACut) {
    InSequence order;
    EXPECT_CALL(get_helpers, get_helpers()).WillOnce(ReturnRef(helpers));
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{not_definition, and_definition, helper}));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(*syntax)));
    EXPECT_CALL(get_helpers, get_helpers()).WillOnce(ReturnRef(helpers));
    EXPECT_CALL(set_definitions, set_definitions(_));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(*syntax)));
    sut.search_model(model, 2);
}

TEST_F(DagModelSearcherTest, ASmallerModelAfterAMoveIsRecordedWithItsIterationAndPrinting) {
    sut.search_model(model, 0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).WillOnce([this](expression&) {
        size = 4;
        return true;
    });
    EXPECT_CALL(set_best, set_best(4, 1, std::string("printed")));
    sut.search_model(model, 1);
}

TEST_F(DagModelSearcherTest, AModelNoSmallerThanTheBestIsNotRecorded) {
    sut.search_model(model, 0);
    size = 12;
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(0);
    sut.search_model(model, 2);
}
