#include <memory>
#include <stdexcept>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/step_propagator.hpp"

namespace {

using ::testing::_;
using ::testing::Return;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockGetSlack {
    MOCK_METHOD(size_t, get_slack, (const invocation*));
};
struct MockSetSlack {
    MOCK_METHOD(void, set_slack, (const invocation*, size_t));
};

// The registry only builds inputs: root owns middle at node 1, which owns leaf at node 2.
struct StepPropagatorTest : public ::testing::Test {
    invocation_registry registry;
    MockGetSlack get_slack;
    MockSetSlack set_slack;
    step_propagator<MockGetSlack, MockSetSlack> sut{get_slack, set_slack};

    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    owned_t root = registry.make_invocation(syntax, {});
    invocation* middle = nullptr;
    invocation* leaf = nullptr;

    void SetUp() override {
        owned_t made_middle = registry.make_invocation(syntax, {});
        owned_t made_leaf = registry.make_invocation(syntax, {});
        middle = made_middle.get();
        leaf = made_leaf.get();
        middle->place_record(2, record{.output = {}, .steps = 10, .subcalls = {}});
        middle->place_record(3, record{.output = {}, .steps = 7, .subcalls = {}});
        middle->attach_subcall(2, std::move(made_leaf));
        root->place_record(1, record{.output = {}, .steps = 20, .subcalls = {}});
        root->attach_subcall(1, std::move(made_middle));
    }
};

}

TEST_F(StepPropagatorTest, EveryOwningRecordUpToTheRootChangesByTheDifference) {
    EXPECT_CALL(get_slack, get_slack(root.get())).WillOnce(Return(50));
    EXPECT_CALL(set_slack, set_slack(root.get(), _));
    sut.propagate_steps(*leaf, 5, 2);
    EXPECT_EQ(middle->get_record(2).steps, 13u);
    EXPECT_EQ(root->get_record(1).steps, 23u);
    EXPECT_EQ(middle->get_record(3).steps, 7u);
}

TEST_F(StepPropagatorTest, TheDataRowsSlackShrinksByWhatWasAdded) {
    EXPECT_CALL(get_slack, get_slack(root.get())).WillOnce(Return(50));
    EXPECT_CALL(set_slack, set_slack(root.get(), 47));
    sut.propagate_steps(*leaf, 5, 2);
}

TEST_F(StepPropagatorTest, RemovingMoreThanIsAddedGrowsTheSlack) {
    EXPECT_CALL(get_slack, get_slack(root.get())).WillOnce(Return(50));
    EXPECT_CALL(set_slack, set_slack(root.get(), 56));
    sut.propagate_steps(*leaf, 1, 7);
    EXPECT_EQ(middle->get_record(2).steps, 4u);
    EXPECT_EQ(root->get_record(1).steps, 14u);
}

TEST_F(StepPropagatorTest, FromADataRowOnlyTheSlackChanges) {
    EXPECT_CALL(get_slack, get_slack(root.get())).WillOnce(Return(50));
    EXPECT_CALL(set_slack, set_slack(root.get(), 49));
    sut.propagate_steps(*root, 3, 2);
    EXPECT_EQ(root->get_record(1).steps, 20u);
}

TEST_F(StepPropagatorTest, AllOfTheSlackCanBeSpent) {
    EXPECT_CALL(get_slack, get_slack(root.get())).WillOnce(Return(3));
    EXPECT_CALL(set_slack, set_slack(root.get(), 0));
    sut.propagate_steps(*root, 3, 0);
}

TEST_F(StepPropagatorTest, SpendingMoreThanTheSlackThrowsInDebug) {
    EXPECT_CALL(get_slack, get_slack(root.get())).WillOnce(Return(3));
    EXPECT_THROW(sut.propagate_steps(*root, 4, 0), std::logic_error);
}
