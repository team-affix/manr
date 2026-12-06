#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/survivor_finder.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using rows_t = std::vector<invocation*>;

// The registry only builds inputs. `outer` has records at nodes 10, 11 and 12.
struct SurvivorFinderTest : public ::testing::Test {
    invocation_registry registry;
    survivor_finder sut;
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    owned_t outer = registry.make_invocation(syntax, {});

    void SetUp() override {
        for (const node_id node : {10, 11, 12})
            outer->place_record(node, record{.output = {}, .steps = 0, .subcalls = {}});
    }
    invocation* attach(invocation& owner, node_id node) {
        owned_t made = registry.make_invocation(syntax, {});
        invocation* const address = made.get();
        made->place_record(20, record{.output = {}, .steps = 0, .subcalls = {}});
        owner.attach_subcall(node, std::move(made));
        return address;
    }
};

}

TEST_F(SurvivorFinderTest, AnInvocationNoRecordOwnsSurvives) {
    EXPECT_EQ(sut.find_survivors({outer.get()}, {10, 11}), (rows_t{outer.get()}));
}

TEST_F(SurvivorFinderTest, AnInvocationMadeAtARemovedNodeDoesNotSurvive) {
    invocation* const inner = attach(*outer, 11);
    EXPECT_EQ(sut.find_survivors({outer.get(), inner}, {10, 11}), (rows_t{outer.get()}));
}

TEST_F(SurvivorFinderTest, AnInvocationMadeFarBelowARemovedNodeDoesNotSurvive) {
    invocation* const middle = attach(*outer, 10);
    invocation* const inner = attach(*middle, 20);
    EXPECT_TRUE(sut.find_survivors({inner}, {10}).empty());
}

TEST_F(SurvivorFinderTest, AnInvocationMadeAtANodeThatStaysSurvives) {
    invocation* const inner = attach(*outer, 12);
    EXPECT_EQ(sut.find_survivors({outer.get(), inner}, {10, 11}), (rows_t{outer.get(), inner}));
}

TEST_F(SurvivorFinderTest, WithNoNodesRemovedEverythingSurvivesInOrder) {
    invocation* const inner = attach(*outer, 11);
    EXPECT_EQ(sut.find_survivors({inner, outer.get()}, {}), (rows_t{inner, outer.get()}));
}

TEST_F(SurvivorFinderTest, NoInvocationsGiveNoSurvivors) {
    EXPECT_TRUE(sut.find_survivors({}, {10}).empty());
}
