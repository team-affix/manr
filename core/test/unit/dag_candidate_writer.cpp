#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_candidate_writer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFitCandidate {
    MOCK_METHOD(std::optional<replacement>, fit_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, std::shared_ptr<const function_definition>),
                (const));
};
struct MockReplaceCut {
    MOCK_METHOD(void, replace_cut, (replacement, const std::vector<dag_usage>&));
};

// A cut of the model rooted at 4 taking its one root usage. By default the candidate fits.
struct DagCandidateWriterTest : public ::testing::Test {
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockReplaceCut> replace_cut;
    dag_candidate_writer<NiceMock<MockFitCandidate>, NiceMock<MockReplaceCut>> sut{fit_candidate, replace_cut};
    expression model{.parameter_count = 1, .roots = {4}, .nodes = {}};
    traced_cut traced{.cut = cut{.expression = &model, .root = 4, .frontier = {}},
                      .region = cut_region{.interior = {4}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(fit_candidate, fit_candidate(_, _, _))
            .WillByDefault([](const traced_cut& fitted, const std::vector<dag_usage>&,
                              std::shared_ptr<const function_definition> written) {
                return std::optional<replacement>(replacement{
                    .cut = fitted.cut, .region = fitted.region, .candidate = std::move(written), .rows = {}});
            });
    }
};

}

TEST_F(DagCandidateWriterTest, AFittedCandidateIsWrittenInPlaceOfTheChosenUsages) {
    EXPECT_CALL(fit_candidate, fit_candidate(Ref(traced), usages, candidate));
    EXPECT_CALL(replace_cut, replace_cut(_, usages)).WillOnce([this](replacement written, const auto&) {
        EXPECT_EQ(written.candidate, candidate);
        EXPECT_EQ(written.cut, traced.cut);
    });
    EXPECT_TRUE(sut.try_write_candidate(traced, usages, candidate));
}

TEST_F(DagCandidateWriterTest, ACandidateThatDoesNotFitWritesNothing) {
    EXPECT_CALL(fit_candidate, fit_candidate(_, _, _)).WillOnce(Return(std::nullopt));
    EXPECT_CALL(replace_cut, replace_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_write_candidate(traced, usages, candidate));
}
