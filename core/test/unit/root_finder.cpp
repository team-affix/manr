#include <memory>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/root_finder.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

// The registry only builds inputs.
struct RootFinderTest : public ::testing::Test {
    invocation_registry registry;
    root_finder sut;
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
};

}

TEST_F(RootFinderTest, AnInvocationNoRecordOwnsIsItsOwnRoot) {
    const owned_t alone = registry.make_invocation(syntax, {});
    EXPECT_EQ(sut.find_root(*alone), alone.get());
}

TEST_F(RootFinderTest, TheRootIsTheTopOfTheCallsThatLedToTheInvocation) {
    owned_t top = registry.make_invocation(syntax, {});
    owned_t middle = registry.make_invocation(syntax, {});
    owned_t bottom = registry.make_invocation(syntax, {});
    invocation* const middle_address = middle.get();
    invocation* const bottom_address = bottom.get();
    middle->place_record(1, record{.output = {}, .steps = 0, .subcalls = {}});
    middle->attach_subcall(1, std::move(bottom));
    top->place_record(2, record{.output = {}, .steps = 0, .subcalls = {}});
    top->attach_subcall(2, std::move(middle));
    EXPECT_EQ(sut.find_root(*bottom_address), top.get());
    EXPECT_EQ(sut.find_root(*middle_address), top.get());
}
