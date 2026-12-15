#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/law_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockApplyLaw {
    MOCK_METHOD(bool, try_apply_law, (expression&, const law&));
};
struct MockPerturbInlining {
    MOCK_METHOD(bool, perturb_inlining, (expression&));
};
struct MockPerturbSharedInlining {
    MOCK_METHOD(bool, perturb_inlining, (expression&));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using perturber_t = law_perturber<NiceMock<MockApplyLaw>, NiceMock<MockPerturbInlining>,
                                  NiceMock<MockPerturbSharedInlining>, NiceMock<MockDraw>>;

// Two nongrowing laws, told apart by their pattern's param (0 and 1), and one growing law, whose pattern is a call
// of `grow`. Draws are scripted in `draws`, in order: the kind out of a thousand, then the law out of the kind's
// laws plus one.
struct LawPerturberTest : public ::testing::Test {
    NiceMock<MockApplyLaw> apply_law;
    NiceMock<MockPerturbInlining> perturb_inlining;
    NiceMock<MockPerturbSharedInlining> perturb_shared_inlining;
    NiceMock<MockDraw> draw;

    std::shared_ptr<const function_definition> grow_definition = std::make_shared<const function_definition>(
        function_definition{.name = "grow", .parameter_count = 0, .callable = {}, .expression = nullptr});
    law_book laws{.nongrowing = {law{.pattern = variable(0), .rewrite = variable(0)},
                                 law{.pattern = variable(1), .rewrite = variable(1)}},
                  .growing = {law{.pattern = term{.content = term::call{.definition = grow_definition,
                                                                         .children = {}}},
                                  .rewrite = variable(0)}}};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};

    std::vector<size_t> draws;
    size_t next_draw;

    perturber_t sut = make_sut(k_core_default_growing_law_permille);

    perturber_t make_sut(size_t growing_permille) {
        return perturber_t{apply_law, perturb_inlining, perturb_shared_inlining, draw, laws, growing_permille};
    }
    static term variable(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    static size_t pattern_param(const law& applied) {
        return std::get<term::param>(applied.pattern.content).index;
    }

    void SetUp() override {
        next_draw = 0;
        ON_CALL(draw, draw(_)).WillByDefault([this](size_t) { return draws.at(next_draw++); });
        ON_CALL(apply_law, try_apply_law(_, _)).WillByDefault(Return(true));
        ON_CALL(perturb_inlining, perturb_inlining(_)).WillByDefault(Return(true));
        ON_CALL(perturb_shared_inlining, perturb_inlining(_)).WillByDefault(Return(true));
    }
};

}

TEST_F(LawPerturberTest, TheDefaultGrowingPermilleIsTwoHundred) {
    EXPECT_EQ(k_core_default_growing_law_permille, 200u);
}

TEST_F(LawPerturberTest, TheKindIsDrawnOutOfAThousandThenTheLawOutOfTheKindsLawsPlusOne) {
    draws = {999, 0};
    InSequence order;
    EXPECT_CALL(draw, draw(1000));
    EXPECT_CALL(draw, draw(3));
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, AGrowingDrawDrawsAmongTheGrowingLawsPlusOne) {
    draws = {199, 0};
    InSequence order;
    EXPECT_CALL(draw, draw(1000));
    EXPECT_CALL(draw, draw(2));
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, ADrawAtTheGrowingPermilleIsNongrowing) {
    draws = {200, 1};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheFirstNongrowingLawIsAppliedWhenDrawn) {
    draws = {999, 0};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 0u);
        return true;
    });
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheGrowingLawIsAppliedWhenDrawn) {
    draws = {0, 0};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([this](expression&, const law& applied) {
        EXPECT_EQ(std::get<term::call>(applied.pattern.content).definition, grow_definition);
        return true;
    });
    EXPECT_CALL(perturb_shared_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheLastNongrowingPlaceInlinesACallOfAHelperCalledOnce) {
    draws = {999, 2};
    EXPECT_CALL(perturb_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(apply_law, try_apply_law(_, _)).Times(0);
    EXPECT_CALL(perturb_shared_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheLastGrowingPlaceInlinesACallOfASharedHelper) {
    draws = {199, 1};
    EXPECT_CALL(perturb_shared_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(apply_law, try_apply_law(_, _)).Times(0);
    EXPECT_CALL(perturb_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheLawChangedTheModelIsReturned) {
    draws = {999, 0};
    ON_CALL(apply_law, try_apply_law(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheInliningChangedTheModelIsReturned) {
    draws = {999, 2};
    ON_CALL(perturb_inlining, perturb_inlining(_)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheSharedInliningChangedTheModelIsReturned) {
    draws = {0, 1};
    ON_CALL(perturb_shared_inlining, perturb_inlining(_)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, AKindWithNoLawsAlwaysInlines) {
    laws.growing.clear();
    perturber_t chosen = make_sut(1000);
    draws = {999, 0};
    EXPECT_CALL(draw, draw(1000));
    EXPECT_CALL(draw, draw(1));
    EXPECT_CALL(perturb_shared_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(chosen.perturb_law(model));
}

TEST_F(LawPerturberTest, AChosenGrowingPermilleOverridesTheDefault) {
    perturber_t chosen = make_sut(0);
    draws = {0, 1};
    EXPECT_CALL(perturb_shared_inlining, perturb_inlining(_)).Times(0);
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    chosen.perturb_law(model);
}
