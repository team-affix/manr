#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/invocation_releaser.hpp"

namespace {

// The registry is the releaser's one collaborator and is named concretely by it, so it is real here.
struct InvocationReleaserTest : public ::testing::Test {
    invocation_registry registry;
    invocation_releaser sut{.registry_ = &registry};
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
};

}

TEST_F(InvocationReleaserTest, ItRemovesTheInvocationFromTheRegistryAndFreesIt) {
    invocation* const released = registry.make_invocation(syntax, {}).release();
    EXPECT_EQ(registry.get_scratch_invocations(syntax.get()).size(), 1u);
    sut(released);
    EXPECT_TRUE(registry.get_scratch_invocations(syntax.get()).empty());
}

TEST_F(InvocationReleaserTest, ItReleasesAnAcceptedInvocationToo) {
    invocation* const released = registry.make_invocation(syntax, {}).release();
    registry.accept_invocation(released);
    sut(released);
    EXPECT_TRUE(registry.get_body_invocations(syntax.get()).empty());
}
