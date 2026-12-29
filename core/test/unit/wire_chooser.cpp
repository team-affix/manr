#include <cstddef>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wire_chooser.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;


struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

// The temperature is 1. The sets are offered in one choice, in proposal order; each weighs e^-(its count - the
// fewest) over how many sets share its count, times a billion.
struct WireChooserTest : public ::testing::Test {
    NiceMock<MockChoose> choose;
    wire_chooser<NiceMock<MockChoose>> sut{choose, 1.0};

    wires_t one{1};
    wires_t two{2, 3};
    wires_t other_two{7, 8};
    wires_t three{4, 5, 6};
};

}

TEST_F(WireChooserTest, OneProposalIsChosenWithoutAChoice) {
    StrictMock<MockChoose> strict_choose;
    wire_chooser<StrictMock<MockChoose>> chooser{strict_choose, 1.0};
    EXPECT_EQ(chooser.choose_wires({three}), three);
}

TEST_F(WireChooserTest, OneEmptyProposalIsChosenWithoutAChoice) {
    StrictMock<MockChoose> strict_choose;
    wire_chooser<StrictMock<MockChoose>> chooser{strict_choose, 1.0};
    EXPECT_EQ(chooser.choose_wires({{}}), wires_t{});
}

TEST_F(WireChooserTest, NoProposalIsRefused) {
    EXPECT_THROW(sut.choose_wires({}), std::logic_error);
}

TEST_F(WireChooserTest, FewerWiresWeighMore) {
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {135335283, 1000000000, 367879441}}))
        .WillOnce(Return(2));
    EXPECT_EQ(sut.choose_wires({three, one, two}), two);
}

TEST_F(WireChooserTest, SetsOfOneCountShareItsWeight) {
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {1000000000, 183939720, 183939720}}))
        .WillOnce(Return(2));
    EXPECT_EQ(sut.choose_wires({one, two, other_two}), other_two);
}

TEST_F(WireChooserTest, TheTemperatureFlattensTheWeights) {
    wire_chooser<NiceMock<MockChoose>> warm{choose, 2.0};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {1000000000, 606530659}})).WillOnce(Return(0));
    EXPECT_EQ(warm.choose_wires({one, two}), one);
}
