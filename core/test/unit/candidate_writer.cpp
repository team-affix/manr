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

struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain, (const traced_cut&, const function_definition&, expression&));
};
struct MockAcceptMove {
    MOCK_METHOD(bool, accept_move, (long long));
};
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

// The cut is in `helper`, an expression other than the model, rooted at node 4. By default the gain is 2 and
// accepted, the candidate fits and its call is written at node 40.
struct CandidateWriterTest : public ::testing::Test {
    NiceMock<MockFindGain> find_gain;
    NiceMock<MockAcceptMove> accept_move;
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockReplaceCut> replace_cut;
    NiceMock<MockTryInlineCall> try_inline_call;
    candidate_writer<NiceMock<MockFindGain>, NiceMock<MockAcceptMove>, NiceMock<MockFitCandidate>,
                     NiceMock<MockReplaceCut>, NiceMock<MockTryInlineCall>>
        sut{find_gain, accept_move, fit_candidate, replace_cut, try_inline_call};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {4}, .nodes = {}};
    traced_cut traced{.cut = cut{.expression = &helper, .root = 4, .frontier = {}},
                      .region = cut_region{.interior = {4}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(find_gain, find_gain(_, _, _)).WillByDefault(Return(std::optional<long long>(2)));
        ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(true));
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

TEST_F(CandidateWriterTest, TheGainIsFoundForTheCutTheCandidateAndTheModel) {
    EXPECT_CALL(find_gain, find_gain(Ref(traced), Ref(*candidate), Ref(model)))
        .WillOnce(Return(std::optional<long long>(2)));
    sut.try_write_candidate(traced, candidate, model);
}

TEST_F(CandidateWriterTest, NoGainMeansNothingIsWritten) {
    ON_CALL(find_gain, find_gain(_, _, _)).WillByDefault(Return(std::optional<long long>()));
    EXPECT_CALL(accept_move, accept_move(_)).Times(0);
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(0);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.try_write_candidate(traced, candidate, model));
}

TEST_F(CandidateWriterTest, TheAcceptorIsAskedAboutTheGainFound) {
    ON_CALL(find_gain, find_gain(_, _, _)).WillByDefault(Return(std::optional<long long>(-3)));
    EXPECT_CALL(accept_move, accept_move(-3)).WillOnce(Return(true));
    sut.try_write_candidate(traced, candidate, model);
}

TEST_F(CandidateWriterTest, AGainTheAcceptorRefusesMeansNothingIsFittedOrWritten) {
    ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(false));
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(0);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.try_write_candidate(traced, candidate, model));
}

TEST_F(CandidateWriterTest, ACandidateThatFailsToFitIsNotWritten) {
    EXPECT_CALL(fit_candidate, fit_candidate(Ref(traced), candidate))
        .WillOnce(Return(std::optional<replacement>()));
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.try_write_candidate(traced, candidate, model));
}

TEST_F(CandidateWriterTest, AFittedCandidateReplacesTheCutThenItsCallIsInlinedWhereTheCutWas) {
    InSequence order;
    EXPECT_CALL(replace_cut, replace_cut(_)).WillOnce([this](replacement written) {
        EXPECT_EQ(written.candidate, candidate);
        EXPECT_EQ(written.cut, traced.cut);
        return cut_call{.call_node = 40, .param_nodes = {41}};
    });
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(helper), 40)).WillOnce(Return(true));
    EXPECT_TRUE(sut.try_write_candidate(traced, candidate, model));
}

TEST_F(CandidateWriterTest, TheModelHasChangedEvenWhenTheCallCannotBeInlined) {
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_TRUE(sut.try_write_candidate(traced, candidate, model));
}
