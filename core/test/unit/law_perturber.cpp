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
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

using perturber_t = law_perturber<NiceMock<MockApplyLaw>, NiceMock<MockPerturbInlining>,
                                  NiceMock<MockGetGrowingPermille>, NiceMock<MockChoose>>;

// Two nongrowing laws, told apart by their pattern's param (0 and 1), and one growing law, whose pattern is a call
// of `grow`. Choices are scripted in `choices`, in order: the kind, growing first, weighed by the growing permille, then
// the law among the kind's laws, plus one for inlining when the kind is growing. The growing permille is 200 unless a
// test sets it.
struct LawPerturberTest : public ::testing::Test {
    NiceMock<MockApplyLaw> apply_law;
    NiceMock<MockPerturbInlining> perturb_inlining;
    NiceMock<MockGetGrowingPermille> get_growing_permille;
    NiceMock<MockChoose> choose;

    std::shared_ptr<const function_definition> grow_definition = std::make_shared<const function_definition>(
        function_definition{.name = "grow", .parameter_count = 0, .callable = {}, .expression = nullptr});
    law_book laws{.nongrowing = {law{.pattern = variable(0), .rewrite = variable(0)},
                                 law{.pattern = variable(1), .rewrite = variable(1)}},
                  .growing = {law{.pattern = term{.content = term::call{.definition = grow_definition,
                                                                         .children = {}}},
                                  .rewrite = variable(0)}}};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};

    std::vector<size_t> choices;
    size_t next_choice;

    perturber_t sut{apply_law, perturb_inlining, get_growing_permille, choose, laws};

    static term variable(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    static size_t pattern_param(const law& applied) {
        return std::get<term::param>(applied.pattern.content).index;
    }

    void SetUp() override {
        next_choice = 0;
        ON_CALL(choose, choose(_)).WillByDefault([this](const choice_options&) { return choices.at(next_choice++); });
        ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(200));
        ON_CALL(apply_law, try_apply_law(_, _)).WillByDefault(Return(true));
        ON_CALL(perturb_inlining, perturb_inlining(_)).WillByDefault(Return(true));
    }
};

}

TEST_F(LawPerturberTest, TheKindIsChosenWeighedByTheGrowingPermilleThenANongrowingLawAmongThemAlone) {
    choices = {1, 0};
    InSequence order;
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {200, 800}}));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}}));
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, AGrowingKindChoosesAmongTheGrowingLawsPlusOne) {
    choices = {0, 0};
    InSequence order;
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {200, 800}}));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}}));
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, TheChosenNongrowingLawIsApplied) {
    choices = {1, 1};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheFirstNongrowingLawIsAppliedWhenChosen) {
    choices = {1, 0};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 0u);
        return true;
    });
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheLastNongrowingLawIsAppliedAndNeverInlines) {
    choices = {1, 1};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([](expression&, const law& applied) {
        EXPECT_EQ(pattern_param(applied), 1u);
        return true;
    });
    EXPECT_CALL(perturb_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheGrowingLawIsAppliedWhenChosen) {
    choices = {0, 0};
    EXPECT_CALL(apply_law, try_apply_law(Ref(model), _)).WillOnce([this](expression&, const law& applied) {
        EXPECT_EQ(std::get<term::call>(applied.pattern.content).definition, grow_definition);
        return true;
    });
    EXPECT_CALL(perturb_inlining, perturb_inlining(_)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, TheLastGrowingPlaceInlinesACall) {
    choices = {0, 1};
    EXPECT_CALL(perturb_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(apply_law, try_apply_law(_, _)).Times(0);
    EXPECT_TRUE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheLawChangedTheModelIsReturned) {
    choices = {1, 0};
    ON_CALL(apply_law, try_apply_law(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, WhetherTheInliningChangedTheModelIsReturned) {
    choices = {0, 1};
    ON_CALL(perturb_inlining, perturb_inlining(_)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_law(model));
}

TEST_F(LawPerturberTest, AGrowingKindWithNoLawsAlwaysInlines) {
    laws.growing.clear();
    perturber_t chosen{apply_law, perturb_inlining, get_growing_permille, choose, laws};
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(1000));
    choices = {0, 0};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {1000, 0}}));
    EXPECT_CALL(choose, choose(choice_options{.count = 1, .weights = {}}));
    EXPECT_CALL(perturb_inlining, perturb_inlining(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(chosen.perturb_law(model));
}

TEST_F(LawPerturberTest, AGrowingPermilleOfZeroLeavesTheGrowingKindNoWeight) {
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(0));
    choices = {1, 1};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {0, 1000}}));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}}));
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, AGrowingPermilleOverAThousandWeighsAThousand) {
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(1500));
    choices = {0, 0};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {1000, 0}}));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}}));
    sut.perturb_law(model);
}

TEST_F(LawPerturberTest, TheGrowingPermilleIsReadAfreshForEveryMove) {
    choices = {1, 0, 1, 0};
    EXPECT_CALL(get_growing_permille, get_growing_permille()).WillOnce(Return(1000)).WillOnce(Return(0));
    InSequence order;
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {1000, 0}}));
    EXPECT_CALL(choose, choose(_));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {0, 1000}}));
    EXPECT_CALL(choose, choose(_));
    sut.perturb_law(model);
    sut.perturb_law(model);
}
