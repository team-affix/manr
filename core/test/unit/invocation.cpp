#include <any>
#include <memory>
#include <stdexcept>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

// The registry only builds inputs here: an invocation is destroyed through its deleter, which needs one.
struct InvocationTest : public ::testing::Test {
    invocation_registry registry;
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    owned_t sut = registry.make_invocation(syntax, {std::any(5), std::any(7)});

    record leaf(int output) const { return record{.output = output, .steps = 0, .subcalls = {}}; }
};

}

TEST_F(InvocationTest, ItHoldsItsBodyAndArguments) {
    EXPECT_EQ(sut->get_callee(), syntax);
    ASSERT_EQ(sut->get_arguments().size(), 2u);
    EXPECT_EQ(std::any_cast<int>(sut->get_arguments()[1]), 7);
    EXPECT_TRUE(sut->get_records().empty());
}

TEST_F(InvocationTest, ItKeepsItsBodyAlive) {
    const std::weak_ptr<const body> watched = syntax;
    syntax.reset();
    EXPECT_FALSE(watched.expired());
    sut.reset();
    EXPECT_TRUE(watched.expired());
}

TEST_F(InvocationTest, ANewInvocationHasNoCaller) {
    EXPECT_EQ(sut->get_site().caller, nullptr);
}

TEST_F(InvocationTest, APlacedRecordIsFoundUnderItsNode) {
    sut->place_record(3, record{.output = 9, .steps = 2, .subcalls = {}});
    EXPECT_EQ(std::any_cast<int>(sut->get_record(3).output), 9);
    EXPECT_EQ(sut->get_record(3).steps, 2u);
    EXPECT_EQ(sut->get_records().size(), 1u);
}

TEST_F(InvocationTest, PlacingTwoRecordsAtOneNodeThrowsInDebug) {
    sut->place_record(3, leaf(1));
    EXPECT_THROW(sut->place_record(3, leaf(2)), std::logic_error);
}

TEST_F(InvocationTest, GettingAMissingRecordThrows) {
    EXPECT_THROW(sut->get_record(3), std::out_of_range);
}

TEST_F(InvocationTest, PlacingARecordSetsTheSiteOfEveryInvocationItOwns) {
    record placed = leaf(1);
    placed.subcalls.push_back(registry.make_invocation(syntax, {}));
    placed.subcalls.push_back(registry.make_invocation(syntax, {}));
    sut->place_record(3, std::move(placed));
    for (const owned_t& subcall : sut->get_record(3).subcalls)
        EXPECT_EQ(subcall->get_site(), (call_site{.caller = sut.get(), .node = 3}));
}

TEST_F(InvocationTest, ATakenRecordLeavesAndKeepsWhatItOwns) {
    record placed = leaf(1);
    placed.subcalls.push_back(registry.make_invocation(syntax, {}));
    const invocation* const subcall = placed.subcalls.front().get();
    sut->place_record(3, std::move(placed));
    const record taken = sut->take_record(3);
    EXPECT_TRUE(sut->get_records().empty());
    EXPECT_EQ(std::any_cast<int>(taken.output), 1);
    ASSERT_EQ(taken.subcalls.size(), 1u);
    EXPECT_EQ(taken.subcalls.front().get(), subcall);
}

TEST_F(InvocationTest, WhatATakenRecordOwnsHasNoCaller) {
    record placed = leaf(1);
    placed.subcalls.push_back(registry.make_invocation(syntax, {}));
    sut->place_record(3, std::move(placed));
    const record taken = sut->take_record(3);
    EXPECT_EQ(taken.subcalls.front()->get_site().caller, nullptr);
}

TEST_F(InvocationTest, TakingAMissingRecordThrowsInDebug) {
    EXPECT_THROW(sut->take_record(3), std::logic_error);
}

TEST_F(InvocationTest, ARecordPlacedInAnotherInvocationMovesTheSites) {
    owned_t other = registry.make_invocation(syntax, {});
    record placed = leaf(1);
    placed.subcalls.push_back(registry.make_invocation(syntax, {}));
    sut->place_record(3, std::move(placed));
    other->place_record(8, sut->take_record(3));
    EXPECT_EQ(other->get_record(8).subcalls.front()->get_site(), (call_site{.caller = other.get(), .node = 8}));
}

TEST_F(InvocationTest, AnAttachedSubcallIsOwnedByTheRecordAndSited) {
    sut->place_record(3, leaf(1));
    owned_t attached = registry.make_invocation(syntax, {});
    const invocation* const subcall = attached.get();
    sut->attach_subcall(3, std::move(attached));
    ASSERT_EQ(sut->get_record(3).subcalls.size(), 1u);
    EXPECT_EQ(sut->get_record(3).subcalls.front().get(), subcall);
    EXPECT_EQ(subcall->get_site(), (call_site{.caller = sut.get(), .node = 3}));
}
