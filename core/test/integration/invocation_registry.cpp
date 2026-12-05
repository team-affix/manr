#include <any>
#include <stdexcept>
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

TEST_F(InvocationRegistryIntegrationTest, ImportingKeepsArgumentsOutputsAndSubcallKeys) {
    owned_t made = scratch.make_invocation(1, {std::any(4), std::any(9)});
    made->outputs.emplace(nullptr, std::any(13));
    made->outputs.emplace(first_call, std::any(4));
    made->subcalls.emplace(second_call, scratch.make_invocation(2, {std::any(9)}));
    const invocation* subcall_address = made->subcalls.at(second_call).get();
    main.import_invocation(made);
    ASSERT_EQ(made->arguments.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(made->arguments[1]), 9);
    EXPECT_EQ(std::any_cast<int>(made->outputs.at(nullptr)), 13);
    EXPECT_EQ(std::any_cast<int>(made->outputs.at(first_call)), 4);
    ASSERT_EQ(made->subcalls.size(), 1u);
    EXPECT_EQ(made->subcalls.at(second_call).get(), subcall_address);
    EXPECT_EQ(std::any_cast<int>(made->subcalls.at(second_call)->arguments[0]), 9);
}

TEST_F(InvocationRegistryIntegrationTest, ImportingPointsEveryDeleterInTheSubtreeAtTheImporter) {
    owned_t made = scratch.make_invocation(1, {});
    made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    made->subcalls.at(first_call)->subcalls.emplace(first_call, scratch.make_invocation(3, {}));
    main.import_invocation(made);
    EXPECT_EQ(made.get_deleter().registry_, &main);
    EXPECT_EQ(made->subcalls.at(first_call).get_deleter().registry_, &main);
    EXPECT_EQ(made->subcalls.at(first_call)->subcalls.at(first_call).get_deleter().registry_, &main);
}

TEST_F(InvocationRegistryIntegrationTest, ImportingKeepsTheImportersOwnInvocations) {
    const owned_t existing = main.make_invocation(1, {});
    owned_t made = scratch.make_invocation(1, {});
    main.import_invocation(made);
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{existing.get(), made.get()}));
}

TEST_F(InvocationRegistryIntegrationTest, ImportingLeavesTheSourcesOtherContextsAlone) {
    const owned_t other_context = scratch.make_invocation(5, {});
    owned_t made = scratch.make_invocation(1, {});
    main.import_invocation(made);
    EXPECT_EQ(scratch.get_context_invocations(5), (invocations_t{other_context.get()}));
    EXPECT_TRUE(main.get_context_invocations(5).empty());
}

TEST_F(InvocationRegistryIntegrationTest, ImportingASubcallAloneLeavesItsParentInTheSource) {
    owned_t parent = scratch.make_invocation(1, {});
    parent->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    parent->subcalls.emplace(second_call, scratch.make_invocation(2, {}));
    const invocation* kept = parent->subcalls.at(second_call).get();
    main.import_invocation(parent->subcalls.at(first_call));
    EXPECT_EQ(scratch.get_context_invocations(1), (invocations_t{parent.get()}));
    EXPECT_EQ(scratch.get_context_invocations(2), (invocations_t{kept}));
    EXPECT_EQ(main.get_context_invocations(2).size(), 1u);
}

TEST_F(InvocationRegistryIntegrationTest, AMixedTreeUnregistersEachInvocationFromItsOwnRegistry) {
    {
        owned_t parent = scratch.make_invocation(1, {});
        parent->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
        parent->subcalls.emplace(second_call, scratch.make_invocation(2, {}));
        main.import_invocation(parent->subcalls.at(first_call));
    }
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_TRUE(scratch.get_context_invocations(2).empty());
    EXPECT_TRUE(main.get_context_invocations(2).empty());
}

TEST_F(InvocationRegistryIntegrationTest, ImportingBackAndForthEndsWhereItStarted) {
    owned_t made = scratch.make_invocation(1, {});
    made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    main.import_invocation(made);
    scratch.import_invocation(made);
    EXPECT_TRUE(main.get_context_invocations(1).empty());
    EXPECT_TRUE(main.get_context_invocations(2).empty());
    EXPECT_EQ(scratch.get_context_invocations(1), (invocations_t{made.get()}));
    EXPECT_EQ(scratch.get_context_invocations(2).size(), 1u);
    EXPECT_EQ(made.get_deleter().registry_, &scratch);
}

TEST_F(InvocationRegistryIntegrationTest, ImportingTheSameInvocationTwiceChangesNothingTheSecondTime) {
    owned_t made = scratch.make_invocation(1, {});
    main.import_invocation(made);
    main.import_invocation(made);
    EXPECT_EQ(main.get_context_invocations(1), (invocations_t{made.get()}));
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryIntegrationTest, AnImportedInvocationOutlivesTheRegistryItCameFrom) {
    owned_t made;
    {
        invocation_registry short_lived;
        made = short_lived.make_invocation(1, {});
        made->subcalls.emplace(first_call, short_lived.make_invocation(2, {}));
        main.import_invocation(made);
        EXPECT_TRUE(short_lived.get_context_invocations(1).empty());
    }
    EXPECT_EQ(main.get_context_invocations(1).size(), 1u);
    made.reset();
    EXPECT_TRUE(main.get_context_invocations(1).empty());
    EXPECT_TRUE(main.get_context_invocations(2).empty());
}

TEST_F(InvocationRegistryIntegrationTest, AWideSubtreeIsImportedCompletely) {
    owned_t made = scratch.make_invocation(0, {});
    std::vector<std::shared_ptr<const node_position>> calls;
    for (size_t index = 0; index < 300; ++index) {
        calls.push_back(positions.make_node_position(nullptr, index));
        made->subcalls.emplace(calls.back(), scratch.make_invocation(1, {std::any(static_cast<int>(index))}));
    }
    main.import_invocation(made);
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(main.get_context_invocations(1).size(), 300u);
}

TEST_F(InvocationRegistryIntegrationTest, ErasingASubcallAfterImportUnwindsItFromTheImporter) {
    owned_t made = scratch.make_invocation(1, {});
    made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    made->subcalls.emplace(second_call, scratch.make_invocation(3, {}));
    main.import_invocation(made);
    made->subcalls.erase(first_call);
    EXPECT_TRUE(main.get_context_invocations(2).empty());
    EXPECT_EQ(main.get_context_invocations(3).size(), 1u);
    EXPECT_TRUE(scratch.get_context_invocations(2).empty());
}

TEST_F(InvocationRegistryIntegrationTest, ASubcallAddedAfterImportFromTheSourceStaysInTheSourceUntilImported) {
    owned_t made = scratch.make_invocation(1, {});
    main.import_invocation(made);
    made->subcalls.emplace(first_call, scratch.make_invocation(2, {}));
    EXPECT_EQ(scratch.get_context_invocations(2).size(), 1u);
    main.import_invocation(made);
    EXPECT_TRUE(scratch.get_context_invocations(2).empty());
    EXPECT_EQ(main.get_context_invocations(2).size(), 1u);
}

TEST_F(InvocationRegistryIntegrationTest, ImportingOneRowPerInvocationPlacesEachUnderItsOwnParent) {
    std::vector<owned_t> rows;
    std::vector<owned_t> results;
    for (int value = 0; value < 50; ++value) {
        rows.push_back(main.make_invocation(0, {std::any(value)}));
        results.push_back(scratch.make_invocation(1, {std::any(value)}));
    }
    for (size_t row = 0; row < rows.size(); ++row) {
        main.import_invocation(results[row]);
        rows[row]->subcalls.emplace(first_call, std::move(results[row]));
    }
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(main.get_context_invocations(1).size(), 50u);
    for (size_t row = 0; row < rows.size(); ++row)
        EXPECT_EQ(std::any_cast<int>(rows[row]->subcalls.at(first_call)->arguments[0]), static_cast<int>(row));
    rows.clear();
    EXPECT_TRUE(main.get_context_invocations(0).empty());
    EXPECT_TRUE(main.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryIntegrationTest, ImportingAnEmptyPointerThrowsInDebug) {
    owned_t empty;
    EXPECT_THROW(main.import_invocation(empty), std::logic_error);
}
