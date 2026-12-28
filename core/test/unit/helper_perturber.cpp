#include <cstddef>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/helper_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockReuseHelpers {
    MOCK_METHOD(bool, try_reuse_helpers, (expression&));
};
struct MockCreateHelper {
    MOCK_METHOD(bool, try_create_helper, (expression&));
};
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

using perturber_t = helper_perturber<NiceMock<MockReuseHelpers>, NiceMock<MockCreateHelper>, NiceMock<MockChoose>>;

// Reuse is the first option, weighed by the default reuse permille, 500. Both moves change the model by default.
struct HelperPerturberTest : public ::testing::Test {
    NiceMock<MockReuseHelpers> reuse_helpers;
    NiceMock<MockCreateHelper> create_helper;
    NiceMock<MockChoose> choose;
    perturber_t sut{reuse_helpers, create_helper, choose};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};

    void SetUp() override {
        ON_CALL(reuse_helpers, try_reuse_helpers(_)).WillByDefault(Return(true));
        ON_CALL(create_helper, try_create_helper(_)).WillByDefault(Return(true));
    }
};

}

TEST_F(HelperPerturberTest, TheDefaultReusePermilleIsFiveHundred) {
    EXPECT_EQ(k_core_default_reuse_permille, 500u);
}

TEST_F(HelperPerturberTest, ReusingAndCreatingAreTwoOptionsWeighedByTheReusePermille) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {500, 500}})).WillOnce(Return(0));
    sut.perturb_helpers(model);
}

TEST_F(HelperPerturberTest, TheFirstOptionReusesTheHelpers) {
    EXPECT_CALL(choose, choose(_)).WillOnce(Return(0));
    EXPECT_CALL(reuse_helpers, try_reuse_helpers(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(create_helper, try_create_helper(_)).Times(0);
    EXPECT_TRUE(sut.perturb_helpers(model));
}

TEST_F(HelperPerturberTest, TheSecondOptionCreatesAHelper) {
    EXPECT_CALL(choose, choose(_)).WillOnce(Return(1));
    EXPECT_CALL(reuse_helpers, try_reuse_helpers(_)).Times(0);
    EXPECT_CALL(create_helper, try_create_helper(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_helpers(model));
}

TEST_F(HelperPerturberTest, WhetherTheReuseChangedTheModelIsReturned) {
    ON_CALL(choose, choose(_)).WillByDefault(Return(0));
    ON_CALL(reuse_helpers, try_reuse_helpers(_)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_helpers(model));
}

TEST_F(HelperPerturberTest, WhetherTheCreationChangedTheModelIsReturned) {
    ON_CALL(choose, choose(_)).WillByDefault(Return(1));
    ON_CALL(create_helper, try_create_helper(_)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_helpers(model));
}

TEST_F(HelperPerturberTest, AChosenReusePermilleOverridesTheDefault) {
    perturber_t always_creating{reuse_helpers, create_helper, choose, 0};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {0, 1000}})).WillOnce(Return(1));
    always_creating.perturb_helpers(model);
}
