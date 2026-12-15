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
struct MockPerturbTerm {
    MOCK_METHOD(bool, perturb_term, (expression&));
};
struct MockPerturbSynthesis {
    MOCK_METHOD(bool, perturb_synthesis, (expression&));
};
struct MockPerturbExtraction {
    MOCK_METHOD(bool, perturb_extraction, (expression&));
};
struct MockReduce {
    MOCK_METHOD(size_t, reduce, (expression&));
};
struct MockInlineSingleCalls {
    MOCK_METHOD(size_t, inline_single_calls, (expression&));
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
    model_searcher<NiceMock<MockSetDefinitions>, NiceMock<MockFindHelpers>, NiceMock<MockPerturbTerm>,
                   NiceMock<MockPerturbSynthesis>, NiceMock<MockPerturbExtraction>, NiceMock<MockReduce>,
                   NiceMock<MockInlineSingleCalls>, NiceMock<MockCountSize>, NiceMock<MockPrintModel>,
                   NiceMock<MockGetBestSize>, NiceMock<MockSetBest>, NiceMock<MockDraw>>;

// The primitives are `not` and `and`; the model calls the one helper `helper`. Draws are scripted in `draws`, in
// order (the move, then whether to simplify, each iteration). The best store is played by `best_size`, which
// `set_best` lowers; the model prints as "printed" and its size is `size`.
struct ModelSearcherTest : public ::testing::Test {
    NiceMock<MockSetDefinitions> set_definitions;
    NiceMock<MockFindHelpers> find_helpers;
    NiceMock<MockPerturbTerm> perturb_term;
    NiceMock<MockPerturbSynthesis> perturb_synthesis;
    NiceMock<MockPerturbExtraction> perturb_extraction;
    NiceMock<MockReduce> reduce;
    NiceMock<MockInlineSingleCalls> inline_single_calls;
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

    searcher_t sut = make_sut(k_core_default_extraction_permille, k_core_default_synthesis_permille,
                              k_core_default_simplification_permille);

    searcher_t make_sut(size_t extraction_permille, size_t synthesis_permille, size_t simplification_permille) {
        return searcher_t{set_definitions, find_helpers, perturb_term, perturb_synthesis, perturb_extraction,
                          reduce, inline_single_calls, count_size, print_model, get_best_size, set_best, draw,
                          definitions_t{not_definition, and_definition}, extraction_permille, synthesis_permille,
                          simplification_permille};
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

TEST_F(ModelSearcherTest, TheFirstSearchSimplifiesAndRecordsTheStartModelBeforeAnyMove) {
    InSequence order;
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{not_definition, and_definition, helper}));
    EXPECT_CALL(reduce, reduce(Ref(*syntax)));
    EXPECT_CALL(inline_single_calls, inline_single_calls(Ref(*syntax)));
    EXPECT_CALL(count_size, count_size(Ref(*syntax))).WillOnce(Return(7));
    EXPECT_CALL(print_model, print_model(Ref(model))).WillOnce(Return("start"));
    EXPECT_CALL(set_best, set_best(7, 0, std::string("start")));
    EXPECT_CALL(draw, draw(_)).Times(0);
    sut.search_model(model, 0);
}

TEST_F(ModelSearcherTest, ALaterSearchMakesNoStartSimplification) {
    draws = {999, 999, 999, 999};
    EXPECT_CALL(reduce, reduce(_)).Times(1);
    sut.search_model(model, 1);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, EachIterationDrawsItsMoveThenWhetherToSimplifyOutOfAThousand) {
    draws = {999, 999, 999, 999};
    EXPECT_CALL(draw, draw(1000)).Times(4);
    sut.search_model(model, 2);
}

TEST_F(ModelSearcherTest, AMoveDrawnUnderTheExtractionPermilleExtracts) {
    draws = {99, 999};
    EXPECT_CALL(perturb_extraction, perturb_extraction(Ref(*syntax))).Times(1);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(0);
    EXPECT_CALL(perturb_term, perturb_term(_)).Times(0);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AMoveDrawnFromTheExtractionPermilleSynthesizes) {
    draws = {100, 999};
    EXPECT_CALL(perturb_extraction, perturb_extraction(_)).Times(0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(*syntax))).Times(1);
    EXPECT_CALL(perturb_term, perturb_term(_)).Times(0);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AMoveDrawnUnderBothPermillesTogetherSynthesizes) {
    draws = {499, 999};
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(*syntax))).Times(1);
    EXPECT_CALL(perturb_term, perturb_term(_)).Times(0);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AMoveDrawnPastBothPermillesTriesATerm) {
    draws = {500, 999};
    EXPECT_CALL(perturb_extraction, perturb_extraction(_)).Times(0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(0);
    EXPECT_CALL(perturb_term, perturb_term(Ref(*syntax))).Times(1);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, TheVocabularyIsThePrimitivesThenTheHelpersSetBeforeEachMove) {
    draws = {999, 999, 999, 999};
    sut.search_model(model, 1);
    InSequence order;
    EXPECT_CALL(find_helpers, find_helpers(Ref(*syntax))).WillOnce(Return(definitions_t{helper}));
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{not_definition, and_definition, helper}));
    EXPECT_CALL(perturb_term, perturb_term(_));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AModelWithNoHelperHasThePrimitivesAloneForVocabulary) {
    ON_CALL(find_helpers, find_helpers(_)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(set_definitions, set_definitions(definitions_t{not_definition, and_definition}));
    sut.search_model(model, 0);
}

TEST_F(ModelSearcherTest, ASimplificationDrawUnderItsPermilleRefreshesReducesThenInlinesAfterTheMove) {
    draws = {999, 999, 999, 249};
    sut.search_model(model, 1);
    InSequence order;
    EXPECT_CALL(set_definitions, set_definitions(_));
    EXPECT_CALL(perturb_term, perturb_term(_));
    EXPECT_CALL(set_definitions, set_definitions(_));
    EXPECT_CALL(reduce, reduce(Ref(*syntax)));
    EXPECT_CALL(inline_single_calls, inline_single_calls(Ref(*syntax)));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ASimplificationDrawAtItsPermilleSkipsSimplifying) {
    draws = {999, 999, 999, 250};
    sut.search_model(model, 1);
    EXPECT_CALL(reduce, reduce(_)).Times(0);
    EXPECT_CALL(inline_single_calls, inline_single_calls(_)).Times(0);
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, AModelNoSmallerThanTheBestIsNotRecorded) {
    best_size = 10;
    EXPECT_CALL(print_model, print_model(_)).Times(0);
    EXPECT_CALL(set_best, set_best(_, _, _)).Times(0);
    sut.search_model(model, 0);
}

TEST_F(ModelSearcherTest, ASmallerModelIsRecordedWithItsIterationAndPrinting) {
    draws = {999, 999, 999, 999};
    sut.search_model(model, 1);
    size = 8;
    EXPECT_CALL(set_best, set_best(8, 2, std::string("printed")));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, IterationsCountOnAcrossSearches) {
    draws = {999, 999, 999, 999, 999, 999};
    size = 9;
    sut.search_model(model, 2);
    size = 8;
    EXPECT_CALL(set_best, set_best(8, 3, std::string("printed")));
    sut.search_model(model, 1);
}

TEST_F(ModelSearcherTest, ChosenPermillesOverrideTheDefaults) {
    searcher_t chosen = make_sut(0, 1000, 1000);
    draws = {0, 999};
    EXPECT_CALL(perturb_extraction, perturb_extraction(_)).Times(0);
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(_)).Times(1);
    EXPECT_CALL(reduce, reduce(_)).Times(2);
    chosen.search_model(model, 1);
}
