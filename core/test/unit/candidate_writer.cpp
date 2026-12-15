#include <memory>
#include <optional>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/candidate_writer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFitCandidate {
    MOCK_METHOD(std::optional<replacement>, fit_candidate,
                (const traced_cut&, std::shared_ptr<const function_definition>));
};
struct MockReplaceCut {
    MOCK_METHOD(cut_call, replace_cut, (replacement));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};

// The cut is in `helper`, an expression other than the model, rooted at node 4. By default the candidate fits and its
// call is written at node 40.
struct CandidateWriterTest : public ::testing::Test {
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockReplaceCut> replace_cut;
    NiceMock<MockTryInlineCall> try_inline_call;
    candidate_writer<NiceMock<MockFitCandidate>, NiceMock<MockReplaceCut>, NiceMock<MockTryInlineCall>> sut{
        fit_candidate, replace_cut, try_inline_call};

    expression helper{.parameter_count = 1, .roots = {4}, .nodes = {}};
    traced_cut traced{.cut = cut{.expression = &helper, .root = 4, .frontier = {}},
                      .region = cut_region{.interior = {4}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(fit_candidate, fit_candidate(_, _))
            .WillByDefault([](const traced_cut& fitted, std::shared_ptr<const function_definition> written) {
                return std::optional<replacement>(replacement{
                    .cut = fitted.cut, .region = fitted.region, .candidate = std::move(written), .rows = {}});
            });
        ON_CALL(replace_cut, replace_cut(_)).WillByDefault(Return(cut_call{.call_node = 40, .param_nodes = {41}}));
        ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(CandidateWriterTest, TheCandidateIsFittedToTheTracedCut) {
    EXPECT_CALL(fit_candidate, fit_candidate(Ref(traced), candidate))
        .WillOnce(Return(std::optional<replacement>(
            replacement{.cut = traced.cut, .region = traced.region, .candidate = candidate, .rows = {}})));
    sut.try_write_candidate(traced, candidate);
}

TEST_F(CandidateWriterTest, ACandidateThatFailsToFitIsNotWritten) {
    EXPECT_CALL(fit_candidate, fit_candidate(Ref(traced), candidate))
        .WillOnce(Return(std::optional<replacement>()));
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.try_write_candidate(traced, candidate));
}

TEST_F(CandidateWriterTest, AFittedCandidateReplacesTheCutThenItsCallIsInlinedWhereTheCutWas) {
    InSequence order;
    EXPECT_CALL(replace_cut, replace_cut(_)).WillOnce([this](replacement written) {
        EXPECT_EQ(written.candidate, candidate);
        EXPECT_EQ(written.cut, traced.cut);
        return cut_call{.call_node = 40, .param_nodes = {41}};
    });
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(helper), 40)).WillOnce(Return(true));
    EXPECT_TRUE(sut.try_write_candidate(traced, candidate));
}

TEST_F(CandidateWriterTest, TheModelHasChangedEvenWhenTheCallCannotBeInlined) {
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_TRUE(sut.try_write_candidate(traced, candidate));
}

TEST_F(CandidateWriterTest, ACandidateThatFitsIsWrittenWhateverItsSize) {
    std::shared_ptr<expression> large =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {0}, .nodes = {}});
    for (node_id id = 0; id < 50; ++id)
        large->nodes.emplace(id, node{.content = node::param{.index = 0}});
    std::shared_ptr<const function_definition> grown = std::make_shared<const function_definition>(
        function_definition{.name = "grown", .parameter_count = 1, .callable = {}, .expression = large});
    EXPECT_CALL(replace_cut, replace_cut(_)).WillOnce(Return(cut_call{.call_node = 40, .param_nodes = {41}}));
    EXPECT_TRUE(sut.try_write_candidate(traced, grown));
}
