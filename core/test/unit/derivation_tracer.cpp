#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/derivation_tracer.hpp"

using ::testing::NiceMock;
using ::testing::Return;

namespace {

struct MockParent {
    MOCK_METHOD(const expr*, parent, (const expr*), (const));
};

struct DerivationTracerTest : ::testing::Test {
    NiceMock<MockParent> parent;
    derivation_tracer<MockParent> tracer{parent};
    expr start{expr::functor{0, {}}};
    expr middle{expr::functor{1, {}}};
    expr end{expr::functor{2, {}}};
};

}

TEST_F(DerivationTracerTest, TheInitialExpressionIsItsOwnDerivation) {
    ON_CALL(parent, parent(&start)).WillByDefault(Return(nullptr));
    EXPECT_EQ(tracer.trace(&start), (std::vector<const expr*>{&start}));
}

TEST_F(DerivationTracerTest, TheParentsAreFollowedBackToTheInitialExpressionInitialFirst) {
    ON_CALL(parent, parent(&end)).WillByDefault(Return(&middle));
    ON_CALL(parent, parent(&middle)).WillByDefault(Return(&start));
    ON_CALL(parent, parent(&start)).WillByDefault(Return(nullptr));
    EXPECT_EQ(tracer.trace(&end), (std::vector<const expr*>{&start, &middle, &end}));
}
