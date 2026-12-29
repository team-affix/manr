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
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain,
                (const traced_cut&, const std::vector<dag_usage>&, const function_definition&), (const));
};
struct MockGetTemperature {
    MOCK_METHOD(double, get_temperature, (), (const));
};
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

// The temperature is 2 unless a test sets it. The options are offered in one choice, the cut first; each weighs
// e^((its gain - the best) / temperature) over how many options share its gain, times a billion. By default every
// candidate gains nothing, so it shares the cut's gain, and the first option, the cut, is chosen.
struct DagCandidateChooserTest : public ::testing::Test {
    NiceMock<MockFindGain> find_gain;
    NiceMock<MockGetTemperature> get_temperature;
    NiceMock<MockChoose> choose;
    dag_candidate_chooser<NiceMock<MockFindGain>, NiceMock<MockGetTemperature>, NiceMock<MockChoose>> sut{
        find_gain, get_temperature, choose};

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
        ON_CALL(find_gain, find_gain(_, _, _)).WillByDefault(Return(std::optional<long long>(0)));
        ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(2.0));
        ON_CALL(choose, choose(_)).WillByDefault(Return(0));
    }
    static std::shared_ptr<const function_definition> make_candidate(std::string name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = std::move(name), .parameter_count = 1, .callable = {}, .expression = nullptr});
    }
    void set_gain(const std::shared_ptr<const function_definition>& candidate, std::optional<long long> gain) {
        ON_CALL(find_gain, find_gain(_, _, Ref(*candidate))).WillByDefault(Return(gain));
    }
};

}

TEST_F(DagCandidateChooserTest, TheGainOfEveryCandidateIsFoundForTheTracedCutAndItsUsages) {
    EXPECT_CALL(find_gain, find_gain(Ref(traced), usages, Ref(*first))).WillOnce(Return(std::optional<long long>(0)));
    EXPECT_CALL(find_gain, find_gain(Ref(traced), usages, Ref(*second))).WillOnce(Return(std::optional<long long>(0)));
    sut.choose_candidate(traced, usages, definitions_t{first, second});
}

TEST_F(DagCandidateChooserTest, TheCutAndEveryCandidateAreOfferedInOneChoiceWeighedByGain) {
    set_gain(first, 2);
    set_gain(second, 4);
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {135335283, 367879441, 1000000000}}))
        .WillOnce(Return(2));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), second);
}

TEST_F(DagCandidateChooserTest, ChoosingTheFirstOptionKeepsTheCut) {
    set_gain(first, 2);
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), nullptr);
}

TEST_F(DagCandidateChooserTest, OptionsSharingAGainShareItsWeight) {
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {333333333, 333333333, 333333333}}))
        .WillOnce(Return(1));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), first);
}

TEST_F(DagCandidateChooserTest, ACandidateThatCannotBeWrittenIsNoOption) {
    set_gain(first, std::nullopt);
    set_gain(second, 2);
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {367879441, 1000000000}})).WillOnce(Return(1));
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first, second}), second);
}

TEST_F(DagCandidateChooserTest, WithNoCandidateThatCanBeWrittenTheCutIsKeptWithoutAChoice) {
    set_gain(first, std::nullopt);
    EXPECT_CALL(choose, choose(_)).Times(0);
    EXPECT_EQ(sut.choose_candidate(traced, usages, definitions_t{first}), nullptr);
}

TEST_F(DagCandidateChooserTest, TheTemperatureIsReadAfreshForEveryChoice) {
    set_gain(first, 2);
    EXPECT_CALL(get_temperature, get_temperature()).WillOnce(Return(2.0)).WillOnce(Return(1.0));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {367879441, 1000000000}}));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {135335283, 1000000000}}));
    sut.choose_candidate(traced, usages, definitions_t{first});
    sut.choose_candidate(traced, usages, definitions_t{first});
}

TEST_F(DagCandidateChooserTest, NoOptionWeighsNothingHoweverFarBehindTheBestItIs) {
    set_gain(first, 1000);
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {1, 1000000000}}));
    sut.choose_candidate(traced, usages, definitions_t{first});
}
