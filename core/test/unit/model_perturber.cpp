#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};
struct MockPerturbLaw {
    MOCK_METHOD(bool, perturb_law, (expression&));
};
struct MockPerturbHelpers {
    MOCK_METHOD(bool, perturb_helpers, (expression&));
};
struct MockPerturbMerge {
    MOCK_METHOD(bool, perturb_merge, (expression&));
};
struct MockPerturbSynthesis {
    MOCK_METHOD(bool, perturb_synthesis, (expression&));
};

// Laws weigh 100, helper moves 50 and merges 30, so synthesis weighs the remaining 820.
struct ModelPerturberTest : public ::testing::Test {
    NiceMock<MockChoose> choose;
    NiceMock<MockPerturbLaw> perturb_law;
    NiceMock<MockPerturbHelpers> perturb_helpers;
    NiceMock<MockPerturbMerge> perturb_merge;
    NiceMock<MockPerturbSynthesis> perturb_synthesis;
    model_perturber<NiceMock<MockChoose>, NiceMock<MockPerturbLaw>, NiceMock<MockPerturbHelpers>,
                    NiceMock<MockPerturbMerge>, NiceMock<MockPerturbSynthesis>>
        sut{choose, perturb_law, perturb_helpers, perturb_merge, perturb_synthesis, 100, 50, 30};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
};

}

TEST_F(ModelPerturberTest, TheKindIsChosenAmongFourWeighedByTheirThousandthsAndSynthesisTheRest) {
    EXPECT_CALL(choose, choose(choice_options{.count = 4, .weights = {100, 50, 30, 820}})).WillOnce(Return(3));
    sut.perturb_model(model);
}

TEST_F(ModelPerturberTest, EachKindMakesItsOwnMoveAlone) {
    ON_CALL(choose, choose(_)).WillByDefault(Return(0));
    EXPECT_CALL(perturb_law, perturb_law(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(perturb_helpers, perturb_helpers(_)).Times(0);
    EXPECT_TRUE(sut.perturb_model(model));
    ON_CALL(choose, choose(_)).WillByDefault(Return(1));
    EXPECT_CALL(perturb_helpers, perturb_helpers(Ref(model))).WillOnce(Return(false));
    EXPECT_FALSE(sut.perturb_model(model));
    ON_CALL(choose, choose(_)).WillByDefault(Return(2));
    EXPECT_CALL(perturb_merge, perturb_merge(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_model(model));
    ON_CALL(choose, choose(_)).WillByDefault(Return(3));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_model(model));
}
