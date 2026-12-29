#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/widening_policy.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockGetVisits {
    MOCK_METHOD(size_t, get_visits, (const uint64_t&), (const));
};
struct MockGetChildren {
    MOCK_METHOD(const std::vector<size_t>&, get_children, (uint64_t), (const));
};
struct MockAddChild {
    MOCK_METHOD(void, add_child, (uint64_t, size_t));
};
struct MockPolicyChoose {
    MOCK_METHOD(size_t, policy_choose,
                (const uint64_t&, const std::vector<size_t>&, const std::vector<size_t>&));
};

using policy_t = widening_policy<NiceMock<MockGetVisits>, NiceMock<MockGetChildren>, NiceMock<MockAddChild>,
                                 NiceMock<MockPolicyChoose>>;

// Widening opens 2 * N^0.5 options at a node visited N times. The children kept are a vector the mocked store hands
// out and the mocked adder appends to.
struct WideningPolicyTest : public ::testing::Test {
    NiceMock<MockGetVisits> get_visits;
    NiceMock<MockGetChildren> get_children;
    NiceMock<MockAddChild> add_child;
    NiceMock<MockPolicyChoose> policy;
    policy_t sut{get_visits, get_children, add_child, policy, 2.0, 0.5};
    std::vector<size_t> open;

    void SetUp() override {
        ON_CALL(get_children, get_children(7)).WillByDefault(ReturnRef(open));
        ON_CALL(add_child, add_child(7, _)).WillByDefault([this](uint64_t, size_t option) {
            open.push_back(option);
        });
        ON_CALL(policy, policy_choose(_, _, _)).WillByDefault(Return(0));
    }
};

}

TEST_F(WideningPolicyTest, AnUnvisitedNodeOpensOneOptionAndTheInnerPolicyChoosesAmongTheOpen) {
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(0));
    EXPECT_CALL(policy, policy_choose(7, _, _)).WillOnce([](const uint64_t&, const std::vector<size_t>& count,
                                                            const std::vector<size_t>& at) {
        EXPECT_EQ(count.size(), 1u);
        return at.at(0);
    });
    const size_t chosen = sut.policy_choose(7, choice_options{.count = 5, .weights = {}},
                                            choice_options{.count = 5, .weights = {}});
    EXPECT_EQ(open.size(), 1u);
    EXPECT_EQ(chosen, open[0]);
}

TEST_F(WideningPolicyTest, ANodeVisitedMoreOpensMoreOptionsEachOnce) {
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(4));
    sut.policy_choose(7, choice_options{.count = 5, .weights = {}}, choice_options{.count = 5, .weights = {}});
    ASSERT_EQ(open.size(), 4u);
    EXPECT_EQ(std::set<size_t>(open.begin(), open.end()).size(), 4u);
}

TEST_F(WideningPolicyTest, NoMoreOptionsOpenThanThereAre) {
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(100));
    sut.policy_choose(7, choice_options{.count = 3, .weights = {}}, choice_options{.count = 3, .weights = {}});
    EXPECT_EQ(std::set<size_t>(open.begin(), open.end()), (std::set<size_t>{0, 1, 2}));
}

TEST_F(WideningPolicyTest, AnOptionOfNoWeightIsNeverOpened) {
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(100));
    const choice_options options{.count = 4, .weights = {5, 0, 1, 0}};
    sut.policy_choose(7, options, options);
    EXPECT_EQ(std::set<size_t>(open.begin(), open.end()), (std::set<size_t>{0, 2}));
}

TEST_F(WideningPolicyTest, OptionsOpenHeaviestFirstThenInOrderAmongEquals) {
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(4));
    const choice_options options{.count = 5, .weights = {2, 7, 0, 7, 3}};
    sut.policy_choose(7, options, options);
    EXPECT_EQ(open, (std::vector<size_t>{1, 3, 4, 0}));
}

TEST_F(WideningPolicyTest, OptionsOfNoWeightsOpenInOrder) {
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(4));
    sut.policy_choose(7, choice_options{.count = 50, .weights = {}}, choice_options{.count = 50, .weights = {}});
    EXPECT_EQ(open, (std::vector<size_t>{0, 1, 2, 3}));
}

#ifdef DEBUG
TEST_F(WideningPolicyTest, AnOpenOptionNoLongerOfferedIsRejected) {
    open = {3};
    const choice_options options{.count = 4, .weights = {1, 1, 1, 0}};
    EXPECT_THROW(sut.policy_choose(7, options, options), std::logic_error);
}
#endif
