#include <any>
#include <memory>
#include <unordered_set>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_position_pool.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using invocations_t = std::unordered_set<const invocation*>;

// Importing between two real registries: whether every invocation ends up known to exactly the right one.
struct InvocationRegistryIntegrationTest : public ::testing::Test {
    node_position_pool positions;
    invocation_registry main;
    invocation_registry scratch;

    const std::shared_ptr<const node_position> first_call = positions.make_node_position(nullptr, 0);
    const std::shared_ptr<const node_position> second_call = positions.make_node_position(nullptr, 1);
};

}

TEST_F(InvocationRegistryIntegrationTest, AnImportedInvocationMovesToTheImporter) {
    owned_t made = scratch.make_invocation(1, {std::any(3)});
    const invocation* address = made.get();
    main.import_invocation(made);
    EXPECT_EQ(made.get(), address);
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{address}));
    EXPECT_EQ(std::any_cast<int>(made->arguments[0]), 3);
}

TEST_F(InvocationRegistryIntegrationTest, EverythingItCalledMovesToo) {
    owned_t made = scratch.make_invocation(1, {});
    made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    made->subcalls.emplace(second_call, scratch.make_invocation(2, {}));
    made->subcalls.at(first_call)->subcalls.emplace(first_call, scratch.make_invocation(3, {}));
    main.import_invocation(made);
    for (const context_id context : {1u, 2u, 3u})
        EXPECT_TRUE(scratch.get_context_invocations(context).empty());
    EXPECT_EQ(main.get_context_invocations(1).size(), 1u);
    EXPECT_EQ(main.get_context_invocations(2).size(), 2u);
    EXPECT_EQ(main.get_context_invocations(3).size(), 1u);
}

TEST_F(InvocationRegistryIntegrationTest, AnImportedInvocationLeavesTheImporterWhenDestroyed) {
    {
        owned_t made = scratch.make_invocation(1, {});
        made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
        main.import_invocation(made);
    }
    EXPECT_TRUE(main.get_context_invocations(1).empty());
    EXPECT_TRUE(main.get_context_invocations(2).empty());
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryIntegrationTest, AttachingAnImportedInvocationUnderAMainOneKeepsItInMain) {
    owned_t row = main.make_invocation(0, {});
    owned_t result = scratch.make_invocation(1, {});
    main.import_invocation(result);
    row->subcalls.emplace(first_call, std::move(result));
    EXPECT_EQ(main.get_context_invocations(1).size(), 1u);
    row->subcalls.erase(first_call);
    EXPECT_TRUE(main.get_context_invocations(1).empty());
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryIntegrationTest, ImportingFromItselfChangesNothing) {
    owned_t made = main.make_invocation(1, {});
    made->subcalls.emplace(first_call, main.make_invocation(2, {}));
    main.import_invocation(made);
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{made.get()}));
    EXPECT_EQ(main.get_context_invocations(2).size(), 1u);
}

TEST_F(InvocationRegistryIntegrationTest, OtherScratchInvocationsStayInTheScratchRegistry) {
    owned_t accepted = scratch.make_invocation(1, {});
    const owned_t rejected = scratch.make_invocation(1, {});
    main.import_invocation(accepted);
    EXPECT_EQ(scratch.get_context_invocations(1), (invocations_t{rejected.get()}));
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{accepted.get()}));
}

TEST_F(InvocationRegistryIntegrationTest, ADeepChainIsImportedCompletely) {
    owned_t top = scratch.make_invocation(0, {});
    invocation* bottom = top.get();
    for (int depth = 0; depth < 2000; ++depth) {
        bottom->subcalls.emplace(first_call, scratch.make_invocation(1, {}));
        bottom = bottom->subcalls.at(first_call).get();
    }
    main.import_invocation(top);
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(main.get_context_invocations(1).size(), 2000u);
}
