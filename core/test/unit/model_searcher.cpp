#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_searcher.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockSetDefinitions {
    MOCK_METHOD(void, set_definitions, (definitions_t));
};
struct MockFindHelpers {
    MOCK_METHOD(definitions_t, find_helpers, (const expression&), (const));
};
struct MockPerturbSynthesis {
    MOCK_METHOD(bool, perturb_synthesis, (expression&));
};
struct MockPerturbLaw {
    MOCK_METHOD(bool, perturb_law, (expression&));
};
struct MockCountSize {
    MOCK_METHOD(size_t, count_size, (expression&));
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
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using searcher_t =
    model_searcher<NiceMock<MockSetDefinitions>, NiceMock<MockFindHelpers>, NiceMock<MockPerturbSynthesis>,
                   NiceMock<MockPerturbLaw>, NiceMock<MockCountSize>, NiceMock<MockPrintModel>,
                   NiceMock<MockGetBestSize>, NiceMock<MockSetBest>, NiceMock<MockDraw>>;

// The primitives are `not` and `and`; the model calls the one helper `helper`. Draws are scripted in `draws`, in
// order (one per iteration: whether to apply a law). The best store is played by `best_size`, which `set_best`
// lowers; the model prints as "printed" and its size is `size`.
struct ModelSearcherTest : public ::testing::Test {
    NiceMock<MockSetDefinitions> set_definitions;
    NiceMock<MockFindHelpers> find_helpers;
    NiceMock<MockPerturbSynthesis> perturb_synthesis;
    NiceMock<MockPerturbLaw> perturb_law;
    NiceMock<MockCountSize> count_size;
    NiceMock<MockPrintModel> print_model;
    NiceMock<MockGetBestSize> get_best_size;
    NiceMock<MockSetBest> set_best;
    NiceMock<MockDraw> draw;

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper",
                            .parameter_count = 1,
                            .callable = {},
                            .expression = std::make_shared<expression>(
                                expression{.parameter_count = 1, .roots = {}, .nodes = {}})});
    std::shared_ptr<expression> syntax =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {1}, .nodes = {}});
    function_definition model{.name = "model", .parameter_count = 2, .callable = {}, .expression = syntax};

    std::vector<size_t> draws;
    size_t next_draw;
    size_t best_size;
    size_t size;

    searcher_t sut = make_sut(k_core_default_law_permille);

    searcher_t make_sut(size_t law_permille) {
        return searcher_t{set_definitions, find_helpers, perturb_synthesis, perturb_law, count_size, print_model,
                          get_best_size,   set_best,     draw,
                          definitions_t{not_definition, and_definition}, law_permille};
    }

    void SetUp() override {
        next_draw = 0;
        best_size = std::numeric_limits<size_t>::max();
        size = 10;
        ON_CALL(find_helpers, find_helpers(_)).WillByDefault(Return(definitions_t{helper}));
        ON_CALL(draw, draw(_)).WillByDefault([this](size_t) { return draws.at(next_draw++); });
        ON_CALL(count_size, count_size(_)).WillByDefault([this](expression&) { return size; });
        ON_CALL(print_model, print_model(_)).WillByDefault(Return("printed"));
        ON_CALL(get_best_size, get_size()).WillByDefault([this]() { return best_size; });
        ON_CALL(set_best, set_best(_, _, _)).WillByDefault([this](size_t recorded, size_t, std::string) {
            best_size = recorded;
        });
    }
};

}

TEST_F(ModelSearcherTest, TheDefaultLawPermilleIsAHundred) {
    EXPECT_EQ(k_core_default_law_permille, 100u);
}

TEST_F(ModelSearcherTest, TheFirstSearchRecordsTheStartModelBeforeAnyMove) {
    InSequence order;
    EXPECT_CALL(count_size, count_size(Ref(*syntax))).WillOnce(Return(7));
    EXPECT_CALL(print_model, print_model(Ref(model))).WillOnce(Return("start"));
    EXPECT_CALL(set_best, set_best(7, 0, std::string("start")));
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(0);
    EXPECT_CALL(perturb_law, perturb_law(_)).Times(0);
    sut.search_model(model, 0);
}

TEST_F(ModelSearcherTest, TheStartModelIsRecordedOnceAcrossSearches) {
    EXPECT_CALL(count_size, count_size(_)).Times(1);
    sut.search_model(model, 0);
    sut.search_model(model, 0);
}

TEST_F(ModelSearcherTest, TheFirstSearchRecordsTheStartModelThenOnceAfterEveryMove) {
    draws = {999, 999};
    EXPECT_CALL(count_size, count_size(Ref(*syntax))).Times(3);
    sut.search_model(model, 2);
}

TEST_F(ModelSearcherTest, EachIterationDrawsOnceOutOfAThousand) {
    draws = {999, 999, 999};
    EXPECT_CALL(draw, draw(1000)).Times(3);
    sut.search_model(model, 3);
}

TEST_F(ModelSearcherTest, ADrawUnderTheLawPermilleAppliesALaw) {
    draws = {99};
    EXPECT_CALL(perturb_law, perturb_law(Ref(*syntax))).Times(1);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(0);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ADrawAtTheLawPermilleReplacesACutBySynthesis) {
    draws = {100};
    EXPECT_CALL(perturb_law, perturb_law(_)).Times(0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(*syntax))).Times(1);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ADrawOfZeroAppliesALaw) {
    draws = {0};
    EXPECT_CALL(perturb_law, perturb_law(Ref(*syntax))).Times(1);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, EachIterationMakesExactlyOneMoveAsItsDrawSays) {
    draws = {500, 0, 999};
    InSequence order;
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_));
    EXPECT_CALL(perturb_law, perturb_law(_));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_));
    sut.search_model(model, 3);
}

TEST_F(ModelSearcherTest, TheVocabularyIsThePrimitivesThenTheHelpersSetBeforeTheDrawAndMove) {
    draws = {999};
    InSequence order;
    EXPECT_CALL(find_helpers, find_helpers(Ref(*syntax))).WillOnce(Return(definitions_t{helper}));
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{not_definition, and_definition, helper}));
    EXPECT_CALL(draw, draw(1000)).WillOnce(Return(999));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, TheVocabularyIsRefreshedEveryIteration) {
    draws = {999, 0, 999};
    EXPECT_CALL(find_helpers, find_helpers(Ref(*syntax))).Times(3).WillRepeatedly(Return(definitions_t{helper}));
    EXPECT_CALL(set_definitions, set_definitions(_)).Times(3);
    sut.search_model(model, 3);
}

TEST_F(ModelSearcherTest, AModelWithNoHelperHasThePrimitivesAloneForVocabulary) {
    draws = {999};
    ON_CALL(find_helpers, find_helpers(_)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{not_definition, and_definition}));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AModelNoSmallerThanTheBestIsNotRecorded) {
    best_size = 10;
    EXPECT_CALL(print_model, print_model(_)).Times(0);
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(0);
    sut.search_model(model, 0);
}

TEST_F(ModelSearcherTest, AMoveThatLeavesTheSizeAloneIsNotRecordedAgain) {
    draws = {999};
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(1);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ASmallerModelIsRecordedWithItsIterationAndPrinting) {
    draws = {999, 999};
    sut.search_model(model, 1);
    size = 8;
    EXPECT_CALL(set_best, set_best(8, 2, std::string("printed")));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ALargerModelAfterAMoveIsNotRecorded) {
    draws = {0};
    sut.search_model(model, 0);
    size = 12;
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(0);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, IterationsCountOnAcrossSearches) {
    draws = {999, 999, 999};
    size = 9;
    sut.search_model(model, 2);
    size = 8;
    EXPECT_CALL(set_best, set_best(8, 3, std::string("printed")));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AChosenLawPermilleOverridesTheDefault) {
    searcher_t chosen = make_sut(1000);
    draws = {999};
    EXPECT_CALL(perturb_law, perturb_law(Ref(*syntax))).Times(1);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(0);
    chosen.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ALawPermilleOfZeroNeverAppliesALaw) {
    searcher_t chosen = make_sut(0);
    draws = {0};
    EXPECT_CALL(perturb_law, perturb_law(_)).Times(0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(*syntax))).Times(1);
    chosen.search_model(model, 1);
}
