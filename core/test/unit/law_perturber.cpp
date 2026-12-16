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
struct MockGetGrowingPermille {
    MOCK_METHOD(size_t, get_growing_permille, (), (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using perturber_t = law_perturber<NiceMock<MockApplyLaw>, NiceMock<MockPerturbInlining>,
                                  NiceMock<MockGetGrowingPermille>, NiceMock<MockDraw>>;

// Two nongrowing laws, told apart by their pattern's param (0 and 1), and one growing law, whose pattern is a call
// of `grow`. Draws are scripted in `draws`, in order: the kind out of a thousand, then the law out of the kind's
// laws, plus one for inlining when the kind is growing. The growing permille is 200 unless a test sets it.
struct LawPerturberTest : public ::testing::Test {
    NiceMock<MockApplyLaw> apply_law;
    NiceMock<MockPerturbInlining> perturb_inlining;
    NiceMock<MockGetGrowingPermille> get_growing_permille;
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

    perturber_t sut{apply_law, perturb_inlining, get_growing_permille, draw, laws};

    static term variable(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    static size_t pattern_param(const law& applied) {
        return std::get<term::param>(applied.pattern.content).index;
    }

    void SetUp() override {
        next_draw = 0;
        ON_CALL(draw, draw(_)).WillByDefault([this](size_t) { return draws.at(next_draw++); });
        ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(200));
        ON_CALL(apply_law, try_apply_law(_, _)).WillByDefault(Return(true));
        ON_CALL(perturb_inlining, perturb_inlining(_)).WillByDefault(Return(true));
    }
};

}

TEST_F(LawPerturberTest, ANongrowingDrawIsOutOfAThousandThenOutOfTheNongrowingLawsAlone) {
    draws = {999, 0};
    InSequence order;
    EXPECT_CALL(draw, draw(1000));
    EXPECT_CALL(draw, draw(2));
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

TEST_F(LawPerturberTest, TheLastNongrowingLawIsAppliedAndNeverInlines) {
    draws = {999, 1};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    EXPECT_CALL(perturb_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheGrowingLawIsAppliedWhenDrawn) {
    draws = {0, 0};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([this](expression&, const law& applied) {
        EXPECT_EQ(std::get<term::call>(applied.pattern.content).definition, grow_definition);
        return true;
    });
    EXPECT_CALL(perturb_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheLastGrowingPlaceInlinesACall) {
    draws = {199, 1};
    EXPECT_CALL(perturb_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(apply_law, try_apply_law(_, _)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheLawChangedTheModelIsReturned) {
    draws = {999, 0};
    ON_CALL(apply_law, try_apply_law(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheInliningChangedTheModelIsReturned) {
    draws = {0, 1};
    ON_CALL(perturb_inlining, perturb_inlining(_)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, AGrowingKindWithNoLawsAlwaysInlines) {
    laws.growing.clear();
    perturber_t chosen{apply_law, perturb_inlining, get_growing_permille, draw, laws};
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(1000));
    draws = {999, 0};
    EXPECT_CALL(draw, draw(1000));
    EXPECT_CALL(draw, draw(1));
    EXPECT_CALL(perturb_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(chosen.perturb_law(model));
}

TEST_F(LawPerturberTest, AGrowingPermilleOfZeroNeverGrows) {
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(0));
    draws = {0, 1};
    EXPECT_CALL(perturb_inlining, perturb_inlining(_)).Times(0);
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, TheGrowingPermilleIsReadOncePerMove) {
    draws = {999, 0, 999, 0};
    EXPECT_CALL(get_growing_permille, get_growing_permille()).Times(2).WillRepeatedly(Return(200));
    sut.perturb_law(model);
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, TheGrowingPermilleIsReadAfreshForEveryMove) {
    // The same kind draw, 500, is growing under 1000 and nongrowing under 0.
    draws = {500, 1, 500, 1};
    EXPECT_CALL(get_growing_permille, get_growing_permille()).WillOnce(Return(1000)).WillOnce(Return(0));
    InSequence order;
    EXPECT_CALL(perturb_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    sut.perturb_law(model);
    sut.perturb_law(model);
}
