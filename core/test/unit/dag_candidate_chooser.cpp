#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_candidate_chooser.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::Ne;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockPlanWrite {
    MOCK_METHOD(std::optional<dag_write_plan>, plan_write,
                (const traced_cut&, const std::vector<dag_usage>&, const function_definition&), (const));
};
struct MockGetTemperature {
    MOCK_METHOD(double, get_temperature, (), (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The temperature is 2 unless a test sets it. The first draw is out of a billion and scaled to the total weight of
// the gains, the cut's gain first; a gain several options share takes a second draw over them, the cut first. By
// default every candidate gains nothing, so it shares the cut's gain.
//
// With one candidate gaining 2, the cut weighs e^-1 and the candidate 1: the cut is kept on draws under
// 1 / (1 + e) of a billion, 268941421.4. At temperature 1 the line is at 1 / (1 + e^2), 119202922.0.
struct DagCandidateChooserTest : public ::testing::Test {
    NiceMock<MockPlanWrite> plan_write;
    NiceMock<MockGetTemperature> get_temperature;
    NiceMock<MockDraw> draw;
    dag_candidate_chooser<NiceMock<MockPlanWrite>, NiceMock<MockGetTemperature>, NiceMock<MockDraw>> sut{
        plan_write, get_temperature, draw};

    expression model{.parameter_count = 1, .roots = {0}, .nodes = {}};
    traced_cut traced{.cut = cut{.expression = &model, .root = 0, .frontier = {}},
                      .region = cut_region{.interior = {0}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    std::shared_ptr<const function_definition> first = make_candidate("first");
    std::shared_ptr<const function_definition> second = make_candidate("second");
    std::shared_ptr<const function_definition> third = make_candidate("third");

    void SetUp() override {
        ON_CALL(plan_write, plan_write(_, _, _)).WillByDefault(Return(make_plan(0)));
        ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(2.0));
    }
    static std::shared_ptr<const function_definition> make_candidate(std::string name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = std::move(name), .parameter_count = 1, .callable = {}, .expression = nullptr});
    }
    // A plan saving `gain` nodes: freeing that many, or adding as many as it loses.
    static std::optional<dag_write_plan> make_plan(long long gain) {
        dag_write_plan planned{.added = gain < 0 ? static_cast<size_t>(-gain) : 0, .freed = {}, .reused = {}};
        for (long long freed = 0; freed < gain; ++freed)
            planned.freed.push_back(static_cast<node_id>(freed));
        return planned;
    }
    void set_gain(const std::shared_ptr<const function_definition>& candidate, std::optional<long long> gain) {
        const std::optional<dag_write_plan> planned = gain.has_value() ? make_plan(gain.value()) : std::nullopt;
        ON_CALL(plan_write, plan_write(_, _, Ref(*candidate))).WillByDefault(Return(planned));
    }
};

}

TEST_F(DagCandidateChooserTest, TheWriteOfEveryCandidateIsPlannedForTheTracedCutAndItsUsages) {
    EXPECT_CALL(plan_write, plan_write(Ref(traced), usages, Ref(*first))).WillOnce(Return(make_plan(0)));
    EXPECT_CALL(plan_write, plan_write(Ref(traced), usages, Ref(*second))).WillOnce(Return(make_plan(0)));
    sut.choose_candidate(traced, usages, definitions_t{first, second});
}

TEST_F(DagCandidateChooserTest, OneNumberIsDrawnOutOfABillionWhenEveryGainIsAnotherOptions) {
    set_gain(first, 2);
    set_gain(second, 4);
    EXPECT_CALL(draw, draw(1000000000u)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(Ne(1000000000u))).Times(0);
    sut.choose_candidate(traced, usages, definitions_t{first, second});
}

TEST_F(DagCandidateChooserTest, AGainSeveralOptionsShareTakesASecondDrawOverThem) {
    EXPECT_CALL(draw, draw(1000000000u)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(4u)).WillOnce(Return(0));
    sut.choose_candidate(traced, usages, definitions_t{first, second, third});
}

TEST_F(DagCandidateChooserTest, ADrawOfZeroKeepsTheCutAsItIs) {
    set_gain(first, -2);
    set_gain(second, -4);
    set_gain(third, -6);
    ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second, third}), nullptr);
}

TEST_F(DagCandidateChooserTest, OptionsSharingAGainAreAlikeWithTheCutFirstThenTheCandidatesInOrder) {
    const definitions_t candidates{first, second, third};
    ON_CALL(draw, draw(1000000000u)).WillByDefault(Return(999999999));
    ON_CALL(draw, draw(4u)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_candidate(traced, usages, candidates), nullptr);
    ON_CALL(draw, draw(4u)).WillByDefault(Return(1));
    EXPECT_EQ(sut.choose_candidate(traced, usages, candidates), first);
    ON_CALL(draw, draw(4u)).WillByDefault(Return(2));
    EXPECT_EQ(sut.choose_candidate(traced, usages, candidates), second);
    ON_CALL(draw, draw(4u)).WillByDefault(Return(3));
    EXPECT_EQ(sut.choose_candidate(traced, usages, candidates), third);
}

TEST_F(DagCandidateChooserTest, ManyCandidatesSharingAGainAreNoLikelierThanOne) {
    // The cut weighs 1 and the three candidates' gain e^-1 together, as one candidate would: the gain is chosen on
    // draws from e / (1 + e), 731058578.6, up.
    set_gain(first, -2);
    set_gain(second, -2);
    set_gain(third, -2);
    const definitions_t candidates{first, second, third};
    ON_CALL(draw, draw(3u)).WillByDefault(Return(1));
    ON_CALL(draw, draw(1000000000u)).WillByDefault(Return(731058578));
    EXPECT_EQ(sut.choose_candidate(traced, usages, candidates), nullptr);
    ON_CALL(draw, draw(1000000000u)).WillByDefault(Return(731058579));
    EXPECT_EQ(sut.choose_candidate(traced, usages, candidates), second);
}

TEST_F(DagCandidateChooserTest, TheLastDrawChoosesTheLastGain) {
    set_gain(first, -2);
    set_gain(second, -4);
    set_gain(third, -6);
    ON_CALL(draw, draw(_)).WillByDefault(Return(999999999));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second, third}), third);
}

TEST_F(DagCandidateChooserTest, ACandidateThatShrinksTheModelIsLikelierThanKeepingTheCut) {
    set_gain(first, 2);
    ON_CALL(draw, draw(_)).WillByDefault(Return(268941421));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), nullptr);
    ON_CALL(draw, draw(_)).WillByDefault(Return(268941422));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), first);
}

TEST_F(DagCandidateChooserTest, ACandidateThatGrowsTheModelIsLessLikelyThanKeepingTheCut) {
    // The cut weighs 1 and the candidate e^-1: the candidate is chosen on draws from e / (1 + e), 731058578.6, up.
    set_gain(first, -2);
    ON_CALL(draw, draw(_)).WillByDefault(Return(731058578));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), nullptr);
    ON_CALL(draw, draw(_)).WillByDefault(Return(731058579));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), first);
}

TEST_F(DagCandidateChooserTest, ALowerTemperatureFavoursTheSmallerModelMoreSteeply) {
    set_gain(first, 2);
    ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(1.0));
    ON_CALL(draw, draw(_)).WillByDefault(Return(119202921));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), nullptr);
    ON_CALL(draw, draw(_)).WillByDefault(Return(119202923));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), first);
}

TEST_F(DagCandidateChooserTest, TheTemperatureIsReadOncePerChoice) {
    EXPECT_CALL(get_temperature, get_temperature()).Times(2).WillRepeatedly(Return(2.0));
    sut.choose_candidate(traced, usages, definitions_t{first});
    sut.choose_candidate(traced, usages, definitions_t{first, second});
}

TEST_F(DagCandidateChooserTest, TheTemperatureIsReadAfreshForEveryChoice) {
    // The same draw keeps the cut at temperature 2 and takes the candidate at temperature 1.
    set_gain(first, 2);
    ON_CALL(draw, draw(_)).WillByDefault(Return(200000000));
    EXPECT_CALL(get_temperature, get_temperature()).WillOnce(Return(2.0)).WillOnce(Return(1.0));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), nullptr);
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), first);
}

TEST_F(DagCandidateChooserTest, ACandidateWithNoGainIsNoOption) {
    // The first candidate could not be inlined: the cut and the second share the second draw, over two.
    set_gain(first, std::nullopt);
    EXPECT_CALL(draw, draw(1000000000u)).WillRepeatedly(Return(0));
    EXPECT_CALL(draw, draw(2u)).WillOnce(Return(0)).WillOnce(Return(1));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), nullptr);
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), second);
}

TEST_F(DagCandidateChooserTest, WhenNoCandidateHasAGainTheCutIsAlwaysKept) {
    set_gain(first, std::nullopt);
    set_gain(second, std::nullopt);
    ON_CALL(draw, draw(_)).WillByDefault(Return(999999999));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), nullptr);
}

TEST_F(DagCandidateChooserTest, AHugeGainIsWeighedAgainstTheBestWithoutOverflowing) {
    // e^(1000000 / 2) overflows a double; weighed against the best, the candidate weighs 1 and the cut nothing.
    set_gain(first, 1000000);
    ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), first);
    ON_CALL(draw, draw(_)).WillByDefault(Return(999999999));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), first);
}

TEST_F(DagCandidateChooserTest, TwoEqualHugeGainsShareTheSecondDraw) {
    set_gain(first, 1000000);
    set_gain(second, 1000000);
    ON_CALL(draw, draw(1000000000u)).WillByDefault(Return(999999999));
    ON_CALL(draw, draw(2u)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), first);
    ON_CALL(draw, draw(2u)).WillByDefault(Return(1));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), second);
}
