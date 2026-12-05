#include <any>
#include <memory>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_position_pool.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct InvocationRegistryTest : public ::testing::Test {
    node_position_pool positions;
    invocation_registry sut;

    const std::shared_ptr<const node_position> first_call = positions.make_node_position(nullptr, 0);
    const std::shared_ptr<const node_position> second_call = positions.make_node_position(nullptr, 1);

    std::unordered_set<const invocation*> of(context_id context) const { return sut.get_context_invocations(context); }
};

}

TEST_F(InvocationRegistryTest, AMadeInvocationHoldsItsContextAndArguments) {
    const owned_t made = sut.make_invocation(3, {std::any(5), std::any(7)});
    EXPECT_EQ(made->context, 3u);
    ASSERT_EQ(made->arguments.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(made->arguments[1]), 7);
    EXPECT_TRUE(made->outputs.empty());
    EXPECT_TRUE(made->subcalls.empty());
}

TEST_F(InvocationRegistryTest, AMadeInvocationIsAmongItsContextsInvocations) {
    const owned_t made = sut.make_invocation(3, {});
    EXPECT_EQ(of(3), (std::unordered_set<const invocation*>{made.get()}));
}

TEST_F(InvocationRegistryTest, AContextNeverInvokedHasNoInvocations) {
    EXPECT_TRUE(sut.get_context_invocations(9).empty());
}

TEST_F(InvocationRegistryTest, ContextsKeepSeparateInvocations) {
    const owned_t first = sut.make_invocation(1, {});
    const owned_t second = sut.make_invocation(2, {});
    const owned_t third = sut.make_invocation(1, {});
    EXPECT_EQ(of(1), (std::unordered_set<const invocation*>{first.get(), third.get()}));
    EXPECT_EQ(of(2), (std::unordered_set<const invocation*>{second.get()}));
}

TEST_F(InvocationRegistryTest, TwoInvocationsWithEqualArgumentsAreBothKept) {
    const owned_t first = sut.make_invocation(1, {std::any(4)});
    const owned_t second = sut.make_invocation(1, {std::any(4)});
    EXPECT_NE(first.get(), second.get());
    EXPECT_EQ(of(1).size(), 2u);
}

TEST_F(InvocationRegistryTest, ADestroyedInvocationLeavesItsContext) {
    owned_t kept = sut.make_invocation(1, {});
    {
        const owned_t dropped = sut.make_invocation(1, {});
        EXPECT_EQ(of(1).size(), 2u);
    }
    EXPECT_EQ(of(1), (std::unordered_set<const invocation*>{kept.get()}));
}

TEST_F(InvocationRegistryTest, AContextWhoseLastInvocationIsDestroyedHasNone) {
    {
        const owned_t only = sut.make_invocation(4, {});
    }
    EXPECT_TRUE(sut.get_context_invocations(4).empty());
}

TEST_F(InvocationRegistryTest, DestroyingAnInvocationDestroysItsSubcallsAndUnregistersThem) {
    {
        owned_t model = sut.make_invocation(0, {});
        owned_t helper = sut.make_invocation(1, {});
        owned_t inner = sut.make_invocation(2, {});
        helper->subcalls.emplace(first_call, std::move(inner));
        model->subcalls.emplace(first_call, std::move(helper));
        EXPECT_EQ(of(1).size(), 1u);
        EXPECT_EQ(of(2).size(), 1u);
    }
    EXPECT_TRUE(sut.get_context_invocations(0).empty());
    EXPECT_TRUE(sut.get_context_invocations(1).empty());
    EXPECT_TRUE(sut.get_context_invocations(2).empty());
}

TEST_F(InvocationRegistryTest, ErasingOneSubcallUnwindsOnlyThatSubtree) {
    owned_t model = sut.make_invocation(0, {});
    model->subcalls.emplace(first_call, sut.make_invocation(1, {std::any(1)}));
    model->subcalls.emplace(second_call, sut.make_invocation(1, {std::any(2)}));
    model->subcalls.at(first_call)->subcalls.emplace(first_call, sut.make_invocation(2, {}));
    const invocation* surviving = model->subcalls.at(second_call).get();

    model->subcalls.erase(first_call);

    EXPECT_EQ(of(0), (std::unordered_set<const invocation*>{model.get()}));
    EXPECT_EQ(of(1), (std::unordered_set<const invocation*>{surviving}));
    EXPECT_TRUE(sut.get_context_invocations(2).empty());
}

TEST_F(InvocationRegistryTest, ReplacingASubcallUnwindsTheOldOneAndRegistersTheNewOne) {
    owned_t model = sut.make_invocation(0, {});
    model->subcalls.emplace(first_call, sut.make_invocation(1, {}));
    model->subcalls.at(first_call) = sut.make_invocation(2, {});
    EXPECT_TRUE(sut.get_context_invocations(1).empty());
    EXPECT_EQ(of(2), (std::unordered_set<const invocation*>{model->subcalls.at(first_call).get()}));
}

TEST_F(InvocationRegistryTest, MovingAnInvocationKeepsItRegistered) {
    owned_t made = sut.make_invocation(1, {});
    const invocation* address = made.get();
    const owned_t moved = std::move(made);
    EXPECT_EQ(of(1), (std::unordered_set<const invocation*>{address}));
}

TEST_F(InvocationRegistryTest, AModelRowPerDataRowIsKeptAndReleasedTogether) {
    {
        std::vector<owned_t> rows;
        for (int value = 0; value < 100; ++value) {
            rows.push_back(sut.make_invocation(0, {std::any(value)}));
            rows.back()->subcalls.emplace(first_call, sut.make_invocation(1, {std::any(value)}));
        }
        EXPECT_EQ(of(0).size(), 100u);
        EXPECT_EQ(of(1).size(), 100u);
    }
    EXPECT_TRUE(sut.get_context_invocations(0).empty());
    EXPECT_TRUE(sut.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryTest, ADeepChainOfSubcallsUnwindsCompletely) {
    {
        owned_t top = sut.make_invocation(0, {});
        invocation* bottom = top.get();
        for (int depth = 0; depth < 2000; ++depth) {
            bottom->subcalls.emplace(first_call, sut.make_invocation(1, {}));
            bottom = bottom->subcalls.at(first_call).get();
        }
        EXPECT_EQ(of(1).size(), 2000u);
    }
    EXPECT_TRUE(sut.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryTest, ErasingAnInvocationTheRegistryDoesNotKnowThrowsInDebug) {
    const invocation stray{.context = 5, .arguments = {}, .outputs = {}, .subcalls = {}};
    EXPECT_THROW(sut.erase_invocation(&stray), std::logic_error);
}

TEST_F(InvocationRegistryTest, TwoRegistriesKeepSeparateInvocations) {
    invocation_registry scratch;
    const owned_t main_row = sut.make_invocation(1, {});
    {
        const owned_t scratch_row = scratch.make_invocation(1, {});
        EXPECT_EQ(of(1), (std::unordered_set<const invocation*>{main_row.get()}));
        EXPECT_EQ(scratch.get_context_invocations(1),
                  (std::unordered_set<const invocation*>{scratch_row.get()}));
    }
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
    EXPECT_EQ(of(1), (std::unordered_set<const invocation*>{main_row.get()}));
}

TEST_F(InvocationRegistryTest, AScratchSubtreeUnderAMainInvocationStaysInTheScratchRegistry) {
    invocation_registry scratch;
    owned_t main_row = sut.make_invocation(0, {});
    main_row->subcalls.emplace(first_call, scratch.make_invocation(1, {}));
    EXPECT_TRUE(sut.get_context_invocations(1).empty());
    EXPECT_EQ(scratch.get_context_invocations(1).size(), 1u);
    main_row->subcalls.erase(first_call);
    EXPECT_TRUE(scratch.get_context_invocations(1).empty());
}

TEST_F(InvocationRegistryTest, ARegisteredInvocationIsAmongItsContextsInvocations) {
    invocation_registry scratch;
    const owned_t made = scratch.make_invocation(6, {});
    sut.register_invocation(made.get());
    EXPECT_EQ(of(6), (std::unordered_set<const invocation*>{made.get()}));
    sut.erase_invocation(made.get());
}

TEST_F(InvocationRegistryTest, RegisteringAnInvocationTwiceThrowsInDebug) {
    const owned_t made = sut.make_invocation(6, {});
    EXPECT_THROW(sut.register_invocation(made.get()), std::logic_error);
}
