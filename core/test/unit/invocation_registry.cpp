#include <any>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using rows_t = std::vector<invocation*>;

struct InvocationRegistryTest : public ::testing::Test {
    invocation_registry sut;
    std::shared_ptr<const body> model = std::make_shared<const body>(std::vector<const type*>{});
    std::shared_ptr<const body> helper = std::make_shared<const body>(std::vector<const type*>{});

    record owning(owned_t owned) const {
        record made{.output = {}, .steps = 0, .subcalls = {}};
        made.subcalls.push_back(std::move(owned));
        return made;
    }
};

}

TEST_F(InvocationRegistryTest, AMadeInvocationHoldsItsBodyAndArguments) {
    const owned_t made = sut.make_invocation(model, {std::any(5), std::any(7)});
    EXPECT_EQ(made->get_callee(), model);
    EXPECT_EQ(std::any_cast<int>(made->get_arguments().at(1)), 7);
}

TEST_F(InvocationRegistryTest, AMadeInvocationIsScratch) {
    const owned_t made = sut.make_invocation(model, {});
    EXPECT_EQ(sut.get_scratch_invocations(model.get()), (rows_t{made.get()}));
    EXPECT_TRUE(sut.get_body_invocations(model.get()).empty());
}

TEST_F(InvocationRegistryTest, ABodyNeverInvokedHasNoInvocations) {
    EXPECT_TRUE(sut.get_scratch_invocations(model.get()).empty());
    EXPECT_TRUE(sut.get_body_invocations(model.get()).empty());
}

TEST_F(InvocationRegistryTest, BodiesKeepSeparateInvocationsInTheOrderMade) {
    const owned_t first = sut.make_invocation(model, {});
    const owned_t second = sut.make_invocation(helper, {});
    const owned_t third = sut.make_invocation(model, {});
    EXPECT_EQ(sut.get_scratch_invocations(model.get()), (rows_t{first.get(), third.get()}));
    EXPECT_EQ(sut.get_scratch_invocations(helper.get()), (rows_t{second.get()}));
}

TEST_F(InvocationRegistryTest, AnAcceptedInvocationIsNoLongerScratch) {
    const owned_t made = sut.make_invocation(model, {});
    sut.accept_invocation(made.get());
    EXPECT_TRUE(sut.get_scratch_invocations(model.get()).empty());
    EXPECT_EQ(sut.get_body_invocations(model.get()), (rows_t{made.get()}));
}

TEST_F(InvocationRegistryTest, AcceptingAnInvocationAcceptsEverythingItCalled) {
    owned_t root = sut.make_invocation(model, {});
    owned_t middle = sut.make_invocation(helper, {});
    owned_t inner = sut.make_invocation(helper, {});
    const rows_t helpers{middle.get(), inner.get()};
    middle->place_record(1, owning(std::move(inner)));
    root->place_record(2, owning(std::move(middle)));
    sut.accept_invocation(root.get());
    EXPECT_TRUE(sut.get_scratch_invocations(helper.get()).empty());
    EXPECT_EQ(sut.get_body_invocations(helper.get()), helpers);
}

TEST_F(InvocationRegistryTest, AcceptingOneInvocationLeavesTheOthersScratch) {
    const owned_t first = sut.make_invocation(model, {});
    const owned_t second = sut.make_invocation(model, {});
    const owned_t third = sut.make_invocation(model, {});
    sut.accept_invocation(first.get());
    EXPECT_EQ(sut.get_scratch_invocations(model.get()), (rows_t{third.get(), second.get()}));
    EXPECT_EQ(sut.get_body_invocations(model.get()), (rows_t{first.get()}));
}

TEST_F(InvocationRegistryTest, AcceptingAnInvocationTwiceThrowsInDebug) {
    const owned_t made = sut.make_invocation(model, {});
    sut.accept_invocation(made.get());
    EXPECT_THROW(sut.accept_invocation(made.get()), std::logic_error);
}

TEST_F(InvocationRegistryTest, ADestroyedScratchInvocationLeaves) {
    const owned_t kept = sut.make_invocation(model, {});
    {
        const owned_t dropped = sut.make_invocation(model, {});
    }
    EXPECT_EQ(sut.get_scratch_invocations(model.get()), (rows_t{kept.get()}));
}

TEST_F(InvocationRegistryTest, ADestroyedAcceptedInvocationLeaves) {
    owned_t first = sut.make_invocation(model, {});
    const owned_t second = sut.make_invocation(model, {});
    const owned_t third = sut.make_invocation(model, {});
    sut.accept_invocation(first.get());
    sut.accept_invocation(second.get());
    sut.accept_invocation(third.get());
    first.reset();
    EXPECT_EQ(sut.get_body_invocations(model.get()), (rows_t{third.get(), second.get()}));
}

TEST_F(InvocationRegistryTest, InvocationsMadeWhileOthersLiveAreAppended) {
    const owned_t first = sut.make_invocation(model, {});
    const owned_t second = sut.make_invocation(model, {});
    const size_t seen = sut.get_scratch_invocations(model.get()).size();
    const owned_t third = sut.make_invocation(model, {});
    const owned_t fourth = sut.make_invocation(model, {});
    const rows_t& rows = sut.get_scratch_invocations(model.get());
    EXPECT_EQ(rows_t(rows.begin() + seen, rows.end()), (rows_t{third.get(), fourth.get()}));
}

TEST_F(InvocationRegistryTest, DestroyingAnInvocationDestroysEverythingItCalled) {
    {
        owned_t root = sut.make_invocation(model, {});
        owned_t middle = sut.make_invocation(helper, {});
        middle->place_record(1, owning(sut.make_invocation(helper, {})));
        root->place_record(2, owning(std::move(middle)));
        sut.accept_invocation(root.get());
        EXPECT_EQ(sut.get_body_invocations(helper.get()).size(), 2u);
    }
    EXPECT_TRUE(sut.get_body_invocations(model.get()).empty());
    EXPECT_TRUE(sut.get_body_invocations(helper.get()).empty());
}

TEST_F(InvocationRegistryTest, DroppingATakenRecordUnwindsOnlyThatSubtree) {
    owned_t root = sut.make_invocation(model, {});
    root->place_record(1, owning(sut.make_invocation(helper, {})));
    root->place_record(2, owning(sut.make_invocation(helper, {})));
    const invocation* const kept = root->get_record(2).subcalls.front().get();
    {
        const record taken = root->take_record(1);
    }
    EXPECT_EQ(sut.get_scratch_invocations(helper.get()), (rows_t{const_cast<invocation*>(kept)}));
}
