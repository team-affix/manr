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
struct MockMixNumber {
    MOCK_METHOD(uint64_t, mix_number, (uint64_t), (const));
};
struct MockPolicyChoose {
    MOCK_METHOD(size_t, policy_choose,
                (const uint64_t&, const std::vector<size_t>&, const std::vector<size_t>&));
};

using policy_t = widening_policy<NiceMock<MockGetVisits>, NiceMock<MockGetChildren>, NiceMock<MockAddChild>,
                                 NiceMock<MockMixNumber>, NiceMock<MockPolicyChoose>>;

// Widening opens 2 * N^0.5 options at a node visited N times. The children kept are a vector the mocked store hands
// out and the mocked adder appends to. Mixing is the identity unless set.
struct WideningPolicyTest : public ::testing::Test {
    NiceMock<MockGetVisits> get_visits;
    NiceMock<MockGetChildren> get_children;
    NiceMock<MockAddChild> add_child;
    NiceMock<MockMixNumber> mix_number;
    NiceMock<MockPolicyChoose> policy;
    policy_t sut{get_visits, get_children, add_child, mix_number, policy, 2.0, 0.5};
    std::vector<size_t> open;

    void SetUp() override {
        ON_CALL(get_children, get_children(7)).WillByDefault(ReturnRef(open));
        ON_CALL(add_child, add_child(7, _)).WillByDefault([this](uint64_t, size_t option) {
            open.push_back(option);
        });
        ON_CALL(mix_number, mix_number(_)).WillByDefault([](uint64_t number) { return number; });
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

TEST_F(WideningPolicyTest, TheSameNodeOpensTheSameOptions) {
    ON_CALL(mix_number, mix_number(_)).WillByDefault([](uint64_t number) { return number * 2654435761u + 17; });
    ON_CALL(get_visits, get_visits(7)).WillByDefault(Return(4));
    const choice_options options{.count = 50, .weights = {}};
    sut.policy_choose(7, options, options);
    const std::vector<size_t> first = open;
    open.clear();
    sut.policy_choose(7, options, options);
    EXPECT_EQ(open, first);
}
