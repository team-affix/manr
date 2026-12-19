#include <algorithm>
#include <cstddef>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wire_trimmer.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wires_t = std::vector<node_id>;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};
struct MockTestSufficiency {
    MOCK_METHOD(bool, test_sufficiency, (const wire_request&, const wires_t&), (const));
};

// By default every draw is its bound less one, which swaps nothing: the wires are tried in their order. The
// sufficiency mock knows a rule: wire 3 and one of wires 5 and 7 suffice.
struct WireTrimmerTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    NiceMock<MockTestSufficiency> test_sufficiency;
    wire_trimmer<NiceMock<MockDraw>, NiceMock<MockTestSufficiency>> sut{draw, test_sufficiency};

    std::vector<node_id> candidates{3, 5, 7, 9};
    std::vector<node_id> current{3, 5, 7, 9};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = true};

    void SetUp() override {
        ON_CALL(draw, draw(_)).WillByDefault([](size_t bound) { return bound - 1; });
        ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
            return follows_rule(wires);
        });
    }
    static bool holds(const wires_t& wires, node_id wire) {
        return std::find(wires.begin(), wires.end(), wire) != wires.end();
    }
    static bool follows_rule(const wires_t& wires) {
        return holds(wires, 3) && (holds(wires, 5) || holds(wires, 7));
    }
};

}

TEST_F(WireTrimmerTest, WiresTriedInTheirOrderLeaveTheFirstOfTwoThatServeTheSamePurposeOut) {
    EXPECT_EQ(sut.trim_wires(request, {3, 5, 7, 9}), (wires_t{3, 7}));
}

TEST_F(WireTrimmerTest, WiresTriedInReverseLeaveTheOtherOut) {
    // Draws 0, 1, 1 shuffle the places to 3, 2, 1, 0: wire 9 is tried first, then 7, 5 and 3.
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(1));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_EQ(sut.trim_wires(request, {3, 5, 7, 9}), (wires_t{3, 5}));
}

TEST_F(WireTrimmerTest, TheDrawsAreBoundedByTheWiresLeftToPlaceDownToTwo) {
    StrictMock<MockDraw> strict_draw;
    wire_trimmer<StrictMock<MockDraw>, NiceMock<MockTestSufficiency>> trimmer{strict_draw, test_sufficiency};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(4)).WillOnce(Return(3));
    EXPECT_CALL(strict_draw, draw(3)).WillOnce(Return(2));
    EXPECT_CALL(strict_draw, draw(2)).WillOnce(Return(1));
    trimmer.trim_wires(request, {3, 5, 7, 9});
}

TEST_F(WireTrimmerTest, OneWireDrawsNothing) {
    StrictMock<MockDraw> strict_draw;
    wire_trimmer<StrictMock<MockDraw>, NiceMock<MockTestSufficiency>> trimmer{strict_draw, test_sufficiency};
    EXPECT_EQ(trimmer.trim_wires(request, {3}), (wires_t{3}));
}

TEST_F(WireTrimmerTest, NoWiresDrawNothingTestNothingAndStayNone) {
    StrictMock<MockDraw> strict_draw;
    StrictMock<MockTestSufficiency> strict_test;
    wire_trimmer<StrictMock<MockDraw>, StrictMock<MockTestSufficiency>> trimmer{strict_draw, strict_test};
    EXPECT_TRUE(trimmer.trim_wires(request, {}).empty());
}

TEST_F(WireTrimmerTest, EachWireIsTriedOnceInTheDrawnOrderWithTheOthersStillKept) {
    // Draws 1, 0, 0 shuffle the places [0 1 2 3] to [0 3 2 1], [2 3 0 1], then [3 2 0 1]: wires 9, 7, 3 and 5 are
    // tried, in that order.
    ON_CALL(draw, draw(4)).WillByDefault(Return(1));
    ON_CALL(draw, draw(3)).WillByDefault(Return(0));
    ON_CALL(draw, draw(2)).WillByDefault(Return(0));
    InSequence order;
    EXPECT_CALL(test_sufficiency, test_sufficiency(Eq(request), wires_t{3, 5, 7}));
    EXPECT_CALL(test_sufficiency, test_sufficiency(Eq(request), wires_t{3, 5}));
    EXPECT_CALL(test_sufficiency, test_sufficiency(Eq(request), wires_t{5}));
    EXPECT_CALL(test_sufficiency, test_sufficiency(Eq(request), wires_t{3}));
    EXPECT_EQ(sut.trim_wires(request, {3, 5, 7, 9}), (wires_t{3, 5}));
}

TEST_F(WireTrimmerTest, TheSurvivorsKeepTheirInputOrder) {
    EXPECT_EQ(sut.trim_wires(request, {9, 7, 1, 3}), (wires_t{7, 3}));
}

TEST_F(WireTrimmerTest, WiresTheOthersCannotDoWithoutAreAllKept) {
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault(Return(false));
    EXPECT_EQ(sut.trim_wires(request, {9, 3, 5}), (wires_t{9, 3, 5}));
}

TEST_F(WireTrimmerTest, WhenNoWiresSufficeEveryWireIsLeftOut) {
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault(Return(true));
    EXPECT_TRUE(sut.trim_wires(request, {9, 3, 5}).empty());
}

TEST_F(WireTrimmerTest, WhateverTheDrawsWhatIsLeftSufficesKeepsItsOrderAndHasNoNeedlessWire) {
    const wires_t wires{9, 5, 1, 3, 7};
    for (size_t first = 0; first < 5; ++first)
        for (size_t second = 0; second < 4; ++second)
            for (size_t third = 0; third < 3; ++third)
                for (size_t fourth = 0; fourth < 2; ++fourth) {
                    NiceMock<MockDraw> scripted;
                    ON_CALL(scripted, draw(5)).WillByDefault(Return(first));
                    ON_CALL(scripted, draw(4)).WillByDefault(Return(second));
                    ON_CALL(scripted, draw(3)).WillByDefault(Return(third));
                    ON_CALL(scripted, draw(2)).WillByDefault(Return(fourth));
                    wire_trimmer<NiceMock<MockDraw>, NiceMock<MockTestSufficiency>> trimmer{scripted,
                                                                                           test_sufficiency};
                    const wires_t trimmed = trimmer.trim_wires(request, wires);
                    EXPECT_TRUE(follows_rule(trimmed));
                    EXPECT_EQ(trimmed.size(), 2u);
                    for (size_t left_out = 0; left_out < trimmed.size(); ++left_out) {
                        wires_t fewer = trimmed;
                        fewer.erase(fewer.begin() + static_cast<std::ptrdiff_t>(left_out));
                        EXPECT_FALSE(follows_rule(fewer));
                    }
                    size_t place = 0;
                    for (const node_id wire : wires)
                        if (place < trimmed.size() && trimmed[place] == wire) ++place;
                    EXPECT_EQ(place, trimmed.size());
                }
}

TEST_F(WireTrimmerTest, EveryChoiceTheRuleAllowsIsReachedBySomeDraws) {
    // Wire 3 with 5, or 3 with 7: which one survives depends only on which of 5 and 7 is tried first.
    bool reached_five = false;
    bool reached_seven = false;
    for (size_t first = 0; first < 3; ++first)
        for (size_t second = 0; second < 2; ++second) {
            NiceMock<MockDraw> scripted;
            ON_CALL(scripted, draw(3)).WillByDefault(Return(first));
            ON_CALL(scripted, draw(2)).WillByDefault(Return(second));
            wire_trimmer<NiceMock<MockDraw>, NiceMock<MockTestSufficiency>> trimmer{scripted, test_sufficiency};
            const wires_t trimmed = trimmer.trim_wires(request, {3, 5, 7});
            reached_five = reached_five || trimmed == wires_t{3, 5};
            reached_seven = reached_seven || trimmed == wires_t{3, 7};
        }
    EXPECT_TRUE(reached_five);
    EXPECT_TRUE(reached_seven);
}
