#include <any>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/replacement_preparer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockDetectMention {
    MOCK_METHOD(bool, detect_mention, (const function_definition&, const body*));
};
struct MockFindRoot {
    MOCK_METHOD(invocation*, find_root, (invocation&));
};
struct MockFindSlack {
    MOCK_METHOD(size_t, find_slack, (const invocation*));
};
struct MockTryTrace {
    MOCK_METHOD(std::optional<record>, try_trace, (const function_definition&, const example&, size_t&));
};
struct MockGetScratchInvocations {
    MOCK_METHOD(const std::vector<invocation*>&, get_scratch_invocations, (const body*));
};
struct MockFindSurvivors {
    MOCK_METHOD(std::vector<invocation*>, find_survivors,
                (const std::vector<invocation*>&, const std::vector<node_id>&));
};
struct MockReadRows {
    MOCK_METHOD(std::vector<cut_row>, read_rows, (const cut&, const cut_region&, const std::vector<invocation*>&));
};

// The registry only builds inputs. Two data rows; the first has two rows of the cut's body, the second has one.
// Examples carry an int input that names them. `scratch` is what the scratch mock lists; the tracer mock appends.
struct ReplacementPreparerTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockDetectMention> detect_mention;
    NiceMock<MockFindRoot> find_root;
    NiceMock<MockFindSlack> find_slack;
    NiceMock<MockTryTrace> try_trace;
    NiceMock<MockGetScratchInvocations> get_scratch_invocations;
    NiceMock<MockFindSurvivors> find_survivors;
    NiceMock<MockReadRows> read_rows;
    replacement_preparer<NiceMock<MockDetectMention>, NiceMock<MockFindRoot>, NiceMock<MockFindSlack>,
                         NiceMock<MockTryTrace>, NiceMock<MockGetScratchInvocations>, NiceMock<MockFindSurvivors>,
                         NiceMock<MockReadRows>>
        sut{detect_mention, find_root, find_slack, try_trace, get_scratch_invocations, find_survivors, read_rows};

    type int_type{.content = std::type_index(typeid(int))};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    type candidate_type{.content = signature};
    type other_type{.content = function_signature{.parameter_types = {}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .function_type = &candidate_type, .callable = {}});
    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{});
    owned_t first_root = registry.make_invocation(syntax, {});
    owned_t second_root = registry.make_invocation(syntax, {});
    owned_t row_a = registry.make_invocation(syntax, {});
    owned_t row_b = registry.make_invocation(syntax, {});
    owned_t row_c = registry.make_invocation(syntax, {});
    owned_t nested = registry.make_invocation(syntax, {});
    cut_trace trace{.traced = cut{.body = syntax.get(), .root = 9, .frontier = {}},
                    .region = cut_region{.interior = {9}, .edges = {}, .reads_arguments = true},
                    .signature = signature,
                    .rows = {}};
    std::vector<invocation*> scratch;
    std::vector<int> traced;

    void SetUp() override {
        trace.rows.push_back(make_row(row_a.get(), 1, 4));
        trace.rows.push_back(make_row(row_b.get(), 2, 6));
        trace.rows.push_back(make_row(row_c.get(), 3, 5));
        ON_CALL(find_root, find_root(Ref(*row_a))).WillByDefault(Return(first_root.get()));
        ON_CALL(find_root, find_root(Ref(*row_b))).WillByDefault(Return(first_root.get()));
        ON_CALL(find_root, find_root(Ref(*row_c))).WillByDefault(Return(second_root.get()));
        ON_CALL(detect_mention, detect_mention(_, _)).WillByDefault(Return(false));
        ON_CALL(find_slack, find_slack(first_root.get())).WillByDefault(Return(10));
        ON_CALL(find_slack, find_slack(second_root.get())).WillByDefault(Return(20));
        ON_CALL(get_scratch_invocations, get_scratch_invocations(syntax.get())).WillByDefault(ReturnRef(scratch));
        // Everything made survives, unless a test says otherwise.
        ON_CALL(find_survivors, find_survivors(_, _))
            .WillByDefault([](const std::vector<invocation*>& invocations, const std::vector<node_id>&) {
                return invocations;
            });
        ON_CALL(read_rows, read_rows(_, _, _)).WillByDefault([](const cut&, const cut_region&,
                                                               const std::vector<invocation*>&) {
            return std::vector<cut_row>();
        });
        // Every trace agrees and spends 3 steps.
        ON_CALL(try_trace, try_trace(_, _, _))
            .WillByDefault([this](const function_definition&, const example& seen, size_t& remaining_steps) {
                traced.push_back(std::any_cast<int>(seen.inputs[0]));
                remaining_steps -= 3;
                return std::optional<record>(record{.output = seen.output, .steps = 3, .subcalls = {}});
            });
    }
    cut_row make_row(invocation* row, int name, size_t freed_steps) const {
        return cut_row{.row = row,
                       .seen = example{.inputs = {std::any(name)}, .output = std::any(name * 10)},
                       .freed_steps = freed_steps};
    }
};

}

TEST_F(ReplacementPreparerTest, ACandidateWhoseTypeIsNotTheCutsSignatureIsRefusedUntraced) {
    const std::shared_ptr<const function_definition> other = std::make_shared<const function_definition>(
        function_definition{.name = "other", .function_type = &other_type, .callable = {}});
    EXPECT_CALL(try_trace, try_trace(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_prepare(trace, other).has_value());
}

TEST_F(ReplacementPreparerTest, ACandidateThatReachesTheCutsBodyIsRefusedUntraced) {
    EXPECT_CALL(detect_mention, detect_mention(Ref(*candidate), syntax.get())).WillOnce(Return(true));
    EXPECT_CALL(try_trace, try_trace(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_prepare(trace, candidate).has_value());
}

TEST_F(ReplacementPreparerTest, TheCandidateIsTracedOnWhatEveryRowSaw) {
    EXPECT_CALL(try_trace, try_trace(Ref(*candidate), _, _)).Times(3);
    ASSERT_TRUE(sut.try_prepare(trace, candidate).has_value());
    EXPECT_EQ(traced, (std::vector<int>{1, 2, 3}));
}

TEST_F(ReplacementPreparerTest, ThePreparedReplacementHoldsTheCutTheCandidateAndARowPerRow) {
    const std::optional<cut_replacement> prepared = sut.try_prepare(trace, candidate);
    ASSERT_TRUE(prepared.has_value());
    EXPECT_EQ(prepared.value().replaced, trace.traced);
    EXPECT_EQ(prepared.value().region, trace.region);
    EXPECT_EQ(prepared.value().candidate, candidate);
    ASSERT_EQ(prepared.value().rows.size(), 3u);
    EXPECT_EQ(prepared.value().rows[1].row, row_b.get());
    EXPECT_EQ(prepared.value().rows[1].freed_steps, 6u);
    EXPECT_EQ(prepared.value().rows[1].call_record.steps, 3u);
    EXPECT_EQ(std::any_cast<int>(prepared.value().rows[1].call_record.output), 20);
}

TEST_F(ReplacementPreparerTest, ADataRowsRowsShareItsSlackPlusAllTheirFreedSteps) {
    std::vector<size_t> counters;
    ON_CALL(try_trace, try_trace(_, _, _))
        .WillByDefault([&counters](const function_definition&, const example& seen, size_t& remaining_steps) {
            counters.push_back(remaining_steps);
            remaining_steps -= 3;
            return std::optional<record>(record{.output = seen.output, .steps = 3, .subcalls = {}});
        });
    ASSERT_TRUE(sut.try_prepare(trace, candidate).has_value());
    // First data row: 10 + 4 + 6, then three fewer. Second: 20 + 5.
    EXPECT_EQ(counters, (std::vector<size_t>{20, 17, 25}));
}

TEST_F(ReplacementPreparerTest, ARowThatDoesNotTraceRefusesTheCandidateAndStopsThere) {
    EXPECT_CALL(try_trace, try_trace(_, _, _))
        .WillOnce([](const function_definition&, const example& seen, size_t&) {
            return std::optional<record>(record{.output = seen.output, .steps = 3, .subcalls = {}});
        })
        .WillOnce([](const function_definition&, const example&, size_t&) { return std::optional<record>(); });
    EXPECT_FALSE(sut.try_prepare(trace, candidate).has_value());
}

TEST_F(ReplacementPreparerTest, ARefusalDropsWhatTheEarlierRowsMade) {
    const std::shared_ptr<const body> made_body = std::make_shared<const body>(std::vector<const type*>{});
    EXPECT_CALL(try_trace, try_trace(_, _, _))
        .WillOnce([this, &made_body](const function_definition&, const example& seen, size_t&) {
            record call_record{.output = seen.output, .steps = 3, .subcalls = {}};
            call_record.subcalls.push_back(registry.make_invocation(made_body, {}));
            return std::optional<record>(std::move(call_record));
        })
        .WillOnce([](const function_definition&, const example&, size_t&) { return std::optional<record>(); });
    EXPECT_FALSE(sut.try_prepare(trace, candidate).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(made_body.get()).empty());
}

TEST_F(ReplacementPreparerTest, RowsOfTheCutsBodyMadeByACallAreTracedNextUnderTheSameCounter) {
    // Tracing row b makes `nested`, an invocation of the cut's body, which the reader turns into a row.
    std::vector<size_t> counters;
    ON_CALL(try_trace, try_trace(_, _, _))
        .WillByDefault([this, &counters](const function_definition&, const example& seen, size_t& remaining_steps) {
            const int name = std::any_cast<int>(seen.inputs[0]);
            traced.push_back(name);
            counters.push_back(remaining_steps);
            remaining_steps -= 3;
            if (name == 2) scratch.push_back(nested.get());
            return std::optional<record>(record{.output = seen.output, .steps = 3, .subcalls = {}});
        });
    EXPECT_CALL(read_rows, read_rows(trace.traced, trace.region, std::vector<invocation*>{}))
        .WillRepeatedly([](const cut&, const cut_region&, const std::vector<invocation*>&) {
            return std::vector<cut_row>();
        });
    EXPECT_CALL(read_rows, read_rows(trace.traced, trace.region, std::vector<invocation*>{nested.get()}))
        .WillOnce([this](const cut&, const cut_region&, const std::vector<invocation*>&) {
            std::vector<cut_row> rows;
            rows.push_back(make_row(nested.get(), 7, 2));
            return rows;
        });
    const std::optional<cut_replacement> prepared = sut.try_prepare(trace, candidate);
    ASSERT_TRUE(prepared.has_value());
    EXPECT_EQ(traced, (std::vector<int>{1, 2, 7, 3}));
    // The nested row's two freed steps go back to the first data row's counter before it is traced.
    EXPECT_EQ(counters, (std::vector<size_t>{20, 17, 16, 25}));
    ASSERT_EQ(prepared.value().rows.size(), 4u);
    EXPECT_EQ(prepared.value().rows[2].row, nested.get());
    EXPECT_EQ(prepared.value().rows[2].freed_steps, 2u);
}

TEST_F(ReplacementPreparerTest, TheRootOfARowMadeByACallIsNeverSought) {
    ON_CALL(try_trace, try_trace(_, _, _))
        .WillByDefault([this](const function_definition&, const example& seen, size_t&) {
            if (std::any_cast<int>(seen.inputs[0]) == 2) scratch.push_back(nested.get());
            return std::optional<record>(record{.output = seen.output, .steps = 3, .subcalls = {}});
        });
    ON_CALL(read_rows, read_rows(_, _, std::vector<invocation*>{nested.get()}))
        .WillByDefault([this](const cut&, const cut_region&, const std::vector<invocation*>&) {
            std::vector<cut_row> rows;
            rows.push_back(make_row(nested.get(), 7, 2));
            return rows;
        });
    EXPECT_CALL(find_root, find_root(_)).Times(3);
    EXPECT_CALL(find_root, find_root(Ref(*nested))).Times(0);
    ASSERT_TRUE(sut.try_prepare(trace, candidate).has_value());
}

TEST_F(ReplacementPreparerTest, OnlyTheInvocationsThatSurviveTheCutsRemovalAreRead) {
    owned_t removed = registry.make_invocation(syntax, {});
    ON_CALL(try_trace, try_trace(_, _, _))
        .WillByDefault([this, &removed](const function_definition&, const example& seen, size_t&) {
            if (std::any_cast<int>(seen.inputs[0]) == 2) scratch = {nested.get(), removed.get()};
            return std::optional<record>(record{.output = seen.output, .steps = 3, .subcalls = {}});
        });
    EXPECT_CALL(find_survivors, find_survivors(_, _)).Times(::testing::AnyNumber());
    EXPECT_CALL(find_survivors,
                find_survivors(std::vector<invocation*>{nested.get(), removed.get()}, trace.region.interior))
        .WillOnce(Return(std::vector<invocation*>{nested.get()}));
    EXPECT_CALL(read_rows, read_rows(_, _, std::vector<invocation*>{})).Times(::testing::AnyNumber());
    EXPECT_CALL(read_rows, read_rows(_, _, std::vector<invocation*>{nested.get()})).Times(1);
    ASSERT_TRUE(sut.try_prepare(trace, candidate).has_value());
}

TEST_F(ReplacementPreparerTest, ScratchInvocationsThatWereThereBeforeAreNotRead) {
    scratch.push_back(nested.get());
    EXPECT_CALL(read_rows, read_rows(_, _, std::vector<invocation*>{})).Times(3);
    ASSERT_TRUE(sut.try_prepare(trace, candidate).has_value());
}

TEST_F(ReplacementPreparerTest, ACutWithNoRowsIsPreparedWithNone) {
    trace.rows.clear();
    const std::optional<cut_replacement> prepared = sut.try_prepare(trace, candidate);
    ASSERT_TRUE(prepared.has_value());
    EXPECT_TRUE(prepared.value().rows.empty());
}
