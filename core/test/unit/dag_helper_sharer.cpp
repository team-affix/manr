#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_helper_sharer.hpp"
#include "value_objects/copied_cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/replacement.hpp"

namespace {

using ::testing::_;
using ::testing::Field;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;
using wiring_t = std::vector<size_t>;
using usages_t = std::vector<dag_usage>;

struct MockCopyCut {
    MOCK_METHOD(copied_cut, copy_cut, (const cut&, const cut_region&, const function_signature&, std::string));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
struct MockMakeWiredCall {
    MOCK_METHOD(definition_t, make_wired_call, (definition_t, const wiring_t&, size_t));
};
struct MockFitCandidate {
    MOCK_METHOD(bool, fits, (const cut&, const usages_t&, definition_t));
    std::optional<replacement> fit_candidate(const traced_cut& traced, const usages_t& usages,
                                             definition_t candidate) {
        if (!fits(traced.cut, usages, candidate)) return std::nullopt;
        return replacement{.cut = traced.cut, .region = traced.region, .candidate = candidate, .rows = {}};
    }
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate, (const traced_cut&, const usages_t&, definition_t));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};

using sharer_t = dag_helper_sharer<NiceMock<MockCopyCut>, NiceMock<MockMakeName>, NiceMock<MockMakeWiredCall>,
                                   NiceMock<MockFitCandidate>, NiceMock<MockTryWriteCandidate>, NiceMock<MockReadCut>>;

// The body is a cut of `helper_context` rooted at 10 and the caller a cut of `model` rooted at 1, each of three
// inputs. The body's copy is `copied`, the call of it `wired_call`; both fit and are written unless a test says
// otherwise. The body read again after the first write is `reread`, which has no rows.
struct DagHelperSharerTest : public ::testing::Test {
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockMakeWiredCall> make_wired_call;
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockReadCut> read_cut;
    sharer_t sut{copy_cut, make_name, make_wired_call, fit_candidate, try_write_candidate, read_cut};

    definition_t copied = std::make_shared<const function_definition>(
        function_definition{.name = "copied", .parameter_count = 3, .callable = {}, .expression = nullptr});
    definition_t wired_call = std::make_shared<const function_definition>(
        function_definition{.name = "wired", .parameter_count = 3, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    expression helper_context{.parameter_count = 2, .roots = {10}, .nodes = {}};
    cut body_cut{.expression = &helper_context, .root = 10, .frontier = {12, 13, 14}};
    cut caller_cut{.expression = &model, .root = 1, .frontier = {3, 4, 5}};
    usages_t body_usages{dag_usage{.parent = 9, .slot = 0}};
    usages_t caller_usages{dag_usage{.parent = 7, .slot = 1}};
    traced_cut body = make_traced(body_cut, {10, 11}, 3, 1);
    traced_cut caller = make_traced(caller_cut, {1, 2}, 3, 1);
    traced_cut reread = make_traced(body_cut, {10, 11}, 3, 0);

    static traced_cut make_traced(const cut& read, std::vector<node_id> interior, size_t input_count,
                                  size_t row_count) {
        traced_cut traced{.cut = read,
                          .region = cut_region{.interior = std::move(interior),
                                               .edges = read.frontier,
                                               .reads_arguments = false},
                          .signature = function_signature{.parameter_count = input_count},
                          .rows = {}};
        for (size_t row = 0; row < row_count; ++row)
            traced.rows.push_back(cut_row{.evaluation = nullptr,
                                          .trace_record = nullptr,
                                          .seen = example_columns{.inputs = columns{.row_count = 0, .bits = {}},
                                                                  .output = bit_column::pack({})},
                                          .interior_steps = 0});
        return traced;
    }

    void SetUp() override {
        ON_CALL(copy_cut, copy_cut(_, _, _, _))
            .WillByDefault(Return(copied_cut{.helper = copied, .copied = {}, .edge_params = {}}));
        ON_CALL(make_name, make_name()).WillByDefault(Return("name"));
        ON_CALL(make_wired_call, make_wired_call(_, _, _)).WillByDefault(Return(wired_call));
        ON_CALL(fit_candidate, fits(_, _, _)).WillByDefault(Return(true));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
        ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(reread));
    }
};

}

TEST_F(DagHelperSharerTest, CutsOfDifferentInputCountsShareNothingAndNothingIsCopied) {
    const traced_cut wider = make_traced(caller_cut, {1, 2}, 4, 1);
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_share_helper(body, body_usages, wider, caller_usages));
}

TEST_F(DagHelperSharerTest, TheHelperIsACopyOfTheBodyUnderANewName) {
    EXPECT_CALL(copy_cut, copy_cut(body_cut, body.region, body.signature, std::string("name")))
        .WillOnce(Return(copied_cut{.helper = copied, .copied = {}, .edge_params = {}}));
    sut.try_share_helper(body, body_usages, caller, caller_usages);
}

TEST_F(DagHelperSharerTest, TheCallHandsTheHelperTheInputsInTheirOrder) {
    EXPECT_CALL(make_wired_call, make_wired_call(copied, wiring_t{0, 1, 2}, 3)).WillOnce(Return(wired_call));
    sut.try_share_helper(body, body_usages, caller, caller_usages);
}

TEST_F(DagHelperSharerTest, BothCallsAreFittedThenBothWrittenTheCallersFirstEachTime) {
    const InSequence sequence;
    EXPECT_CALL(fit_candidate, fits(caller_cut, caller_usages, wired_call)).WillOnce(Return(true));
    EXPECT_CALL(fit_candidate, fits(body_cut, body_usages, wired_call)).WillOnce(Return(true));
    EXPECT_CALL(try_write_candidate,
                try_write_candidate(Field(&traced_cut::cut, caller_cut), caller_usages, wired_call))
        .WillOnce(Return(true));
    EXPECT_CALL(try_write_candidate, try_write_candidate(Field(&traced_cut::cut, body_cut), body_usages, wired_call))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.try_share_helper(body, body_usages, caller, caller_usages));
}

TEST_F(DagHelperSharerTest, ACallThatDoesNotFitTheCallerWritesNothingAndIsNotFittedAtTheBody) {
    EXPECT_CALL(fit_candidate, fits(body_cut, _, _)).Times(0);
    EXPECT_CALL(fit_candidate, fits(caller_cut, _, _)).WillOnce(Return(false));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_share_helper(body, body_usages, caller, caller_usages));
}

TEST_F(DagHelperSharerTest, ACallThatDoesNotFitTheBodyWritesNothing) {
    ON_CALL(fit_candidate, fits(body_cut, _, _)).WillByDefault(Return(false));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_share_helper(body, body_usages, caller, caller_usages));
}

TEST_F(DagHelperSharerTest, TheBodyIsReadAgainAfterTheFirstWriteAndWrittenAsReadThen) {
    const InSequence sequence;
    EXPECT_CALL(try_write_candidate, try_write_candidate(Field(&traced_cut::cut, caller_cut), _, _))
        .WillOnce(Return(true));
    EXPECT_CALL(read_cut, read_cut(body_cut)).WillOnce(Return(reread));
    EXPECT_CALL(try_write_candidate, try_write_candidate(Field(&traced_cut::rows, ::testing::IsEmpty()), _, _))
        .WillOnce(Return(true));
    sut.try_share_helper(body, body_usages, caller, caller_usages);
}

TEST_F(DagHelperSharerTest, ACallersWriteThatFailsChangesNothingAndTheBodyIsNotWritten) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillOnce(Return(false));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_FALSE(sut.try_share_helper(body, body_usages, caller, caller_usages));
}

TEST_F(DagHelperSharerTest, TheModelChangedEvenWhenTheBodysWriteFails) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillOnce(Return(true)).WillOnce(Return(false));
    EXPECT_TRUE(sut.try_share_helper(body, body_usages, caller, caller_usages));
}
