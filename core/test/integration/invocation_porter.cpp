#include <any>
#include <memory>
#include <unordered_set>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/invocation_porter.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_position_pool.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using invocations_t = std::unordered_set<const invocation*>;

// Porting between two real registries: whether every invocation ends up known to exactly the right one.
struct InvocationPorterIntegrationTest : public ::testing::Test {
    node_position_pool positions;
    invocation_registry main;
    invocation_registry scratch;
    invocation_porter sut;

    const std::shared_ptr<const node_position> first_call = positions.make_node_position(nullptr, 0);
    const std::shared_ptr<const node_position> second_call = positions.make_node_position(nullptr, 1);
};

}

TEST_F(InvocationPorterIntegrationTest, APortedInvocationMovesToTheTarget) {
    owned_t made = scratch.make_invocation(1, {std::any(3)});
    const invocation* address = made.get();
    sut.port_invocation(made, main);
    EXPECT_EQ(made.get(), address);
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{address}));
    EXPECT_EQ(std::any_cast<int>(made->arguments[0]), 3);
}

TEST_F(InvocationPorterIntegrationTest, EverythingItCalledMovesToo) {
    owned_t made = scratch.make_invocation(1, {});
    made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    made->subcalls.emplace(second_call, scratch.make_invocation(2, {}));
    made->subcalls.at(first_call)->subcalls.emplace(first_call, scratch.make_invocation(3, {}));
    sut.port_invocation(made, main);
    for (const context_id context : {1u, 2u, 3u})
        EXPECT_TRUE(scratch.get_context_invocations(context).empty());
    EXPECT_EQ(main.get_context_invocations(1).size(), 1u);
    EXPECT_EQ(main.get_context_invocations(2).size(), 2u);
    EXPECT_EQ(main.get_context_invocations(3).size(), 1u);
}

TEST_F(InvocationPorterIntegrationTest, APortedInvocationLeavesTheTargetWhenDestroyed) {
    {
        owned_t made = scratch.make_invocation(1, {});
        made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
        sut.port_invocation(made, main);
    }
    EXPECT_TRUE(main.get_context_invocations(1).empty());
    EXPECT_TRUE(main.get_context_invocations(2).empty());
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
}

TEST_F(InvocationPorterIntegrationTest, AttachingAPortedInvocationUnderAMainOneKeepsItInMain) {
    owned_t row = main.make_invocation(0, {});
    owned_t result = scratch.make_invocation(1, {});
    sut.port_invocation(result, main);
    row->subcalls.emplace(first_call, std::move(result));
    EXPECT_EQ(main.get_context_invocations(1).size(), 1u);
    row->subcalls.erase(first_call);
    EXPECT_TRUE(main.get_context_invocations(1).empty());
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
}

TEST_F(InvocationPorterIntegrationTest, PortingIntoItsOwnRegistryChangesNothing) {
    owned_t made = main.make_invocation(1, {});
    made->subcalls.emplace(first_call, main.make_invocation(2, {}));
    sut.port_invocation(made, main);
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{made.get()}));
    EXPECT_EQ(main.get_context_invocations(2).size(), 1u);
}

TEST_F(InvocationPorterIntegrationTest, OtherScratchInvocationsStayInTheScratchRegistry) {
    owned_t accepted = scratch.make_invocation(1, {});
    const owned_t rejected = scratch.make_invocation(1, {});
    sut.port_invocation(accepted, main);
    EXPECT_EQ(scratch.get_context_invocations(1), (invocations_t{rejected.get()}));
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{accepted.get()}));
}

TEST_F(InvocationPorterIntegrationTest, ADeepChainIsPortedCompletely) {
    owned_t top = scratch.make_invocation(0, {});
    invocation* bottom = top.get();
    for (int depth = 0; depth < 2000; ++depth) {
        bottom->subcalls.emplace(first_call, scratch.make_invocation(1, {}));
        bottom = bottom->subcalls.at(first_call).get();
    }
    sut.port_invocation(top, main);
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(main.get_context_invocations(1).size(), 2000u);
}
