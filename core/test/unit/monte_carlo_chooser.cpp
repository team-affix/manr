#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/monte_carlo_chooser.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockChooseInTree {
    MOCK_METHOD(size_t, choose, (const choice_options&, const choice_options&));
};

struct MonteCarloChooserTest : public ::testing::Test {
    NiceMock<MockChooseInTree> choose_in_tree;
    monte_carlo_chooser<NiceMock<MockChooseInTree>> sut{choose_in_tree};
    choice_options options{.count = 3, .weights = {}};
};

}

TEST_F(MonteCarloChooserTest, TheOptionsAreHandedToTheTreeSearchAsTheirCountAndTheirChoices) {
    EXPECT_CALL(choose_in_tree, choose(Ref(options), Ref(options))).WillOnce(Return(1));
    EXPECT_EQ(sut.choose(options), 1u);
}

#ifdef DEBUG
TEST_F(MonteCarloChooserTest, AChoiceThatIsNoOptionIsRejected) {
    EXPECT_CALL(choose_in_tree, choose(Ref(options), Ref(options))).WillOnce(Return(3));
    EXPECT_THROW(sut.choose(options), std::logic_error);
}
#endif
