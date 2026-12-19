#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_wired_synthesis_perturber.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;
using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;

struct MockMakeCut {
    MOCK_METHOD(std::optional<dag_cut>, make_cut, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockFindWireCandidates {
    MOCK_METHOD(wires_t, find_candidates, (const traced_cut&), (const));
};
struct MockCollectWireProposals {
    MOCK_METHOD(proposals_t, collect_proposals, (const wire_request&), (const));
};
struct MockChooseWires {
    MOCK_METHOD(wires_t, choose_wires, (const proposals_t&));
};
struct MockRewireCut {
    MOCK_METHOD(traced_cut, rewire_cut, (const traced_cut&, const wires_t&), (const));
};
struct MockDeduplicateRows {
    MOCK_METHOD(std::vector<example>, deduplicate_rows, (const std::vector<cut_row>&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(definitions_t, collect_candidates, (const function_signature&, const std::vector<example>&));
};
struct MockChooseCandidate {
    MOCK_METHOD(std::shared_ptr<const function_definition>, choose_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, const definitions_t&));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, std::shared_ptr<const function_definition>));
};
struct MockCoolNode {
    MOCK_METHOD(void, cool_node, (node_id));
};
struct MockIncrementRewired {
    MOCK_METHOD(void, increment_rewired, ());
};
struct MockIncrementWritten {
    MOCK_METHOD(void, increment_written, ());
};

using perturber_t =
    dag_wired_synthesis_perturber<NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockFindWireCandidates>,
                                  NiceMock<MockCollectWireProposals>, NiceMock<MockChooseWires>,
                                  NiceMock<MockRewireCut>, NiceMock<MockDeduplicateRows>,
                                  NiceMock<MockCollectCandidates>, NiceMock<MockChooseCandidate>,
                                  NiceMock<MockTryWriteCandidate>, NiceMock<MockCoolNode>,
                                  NiceMock<MockIncrementRewired>, NiceMock<MockIncrementWritten>>;

// The cut made is rooted at 1 with node 4 its one edge, and reads the arguments; its candidates are 4, 5 and 6. Two
// sets are proposed, its own edge and wires 5 and 6, and by default its own is chosen. Rewired to 5 and 6 it takes
// three inputs and sees other rows. The deduplicator reads the first row of what it is handed, none from no rows;
// two candidates are collected, the chooser picks the first, and it is written.
struct DagWiredSynthesisPerturberTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockFindWireCandidates> find_wire_candidates;
    NiceMock<MockCollectWireProposals> collect_wire_proposals;
    NiceMock<MockChooseWires> choose_wires;
    NiceMock<MockRewireCut> rewire_cut;
    NiceMock<MockDeduplicateRows> deduplicate_rows;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockChooseCandidate> choose_candidate;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockCoolNode> cool_node;
    NiceMock<MockIncrementRewired> increment_rewired;
    NiceMock<MockIncrementWritten> increment_written;
    perturber_t sut{make_cut,          read_cut,         find_wire_candidates, collect_wire_proposals,
                    choose_wires,      rewire_cut,       deduplicate_rows,     collect_candidates,
                    choose_candidate,  try_write_candidate, cool_node,         increment_rewired,
                    increment_written};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut made{.expression = &model, .root = 1, .frontier = {4}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    wires_t candidates{4, 5, 6};
    wires_t own{4};
    wires_t other{5, 6};
    example_columns seen{.inputs = columns{.row_count = 2,
                                           .bits = {bit_column::pack({true, false}), bit_column::pack({true, true})}},
                         .output = bit_column::pack({false, true})};
    example_columns rewired_seen{
        .inputs = columns{.row_count = 2,
                          .bits = {bit_column::pack({false, false}), bit_column::pack({true, false}),
                                   bit_column::pack({true, true})}},
        .output = bit_column::pack({false, true})};
    traced_cut traced{.cut = made,
                      .region = cut_region{.interior = {1}, .edges = own, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 2},
                      .rows = {cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = seen,
                                       .interior_steps = 1}}};
    traced_cut rewired{.cut = made,
                       .region = cut_region{.interior = {1}, .edges = other, .reads_arguments = true},
                       .signature = function_signature{.parameter_count = 3},
                       .rows = {cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = rewired_seen,
                                        .interior_steps = 1}}};
    example row{.inputs = {true, true}, .output = false};
    example rewired_row{.inputs = {false, true, true}, .output = false};
    std::shared_ptr<const function_definition> first_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "second", .parameter_count = 2, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(dag_cut{.cut = made, .usages = usages}));
        ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
        ON_CALL(find_wire_candidates, find_candidates(_)).WillByDefault(Return(candidates));
        ON_CALL(collect_wire_proposals, collect_proposals(_)).WillByDefault(Return(proposals_t{own, other}));
        ON_CALL(choose_wires, choose_wires(_)).WillByDefault(Return(own));
        ON_CALL(rewire_cut, rewire_cut(_, _)).WillByDefault(Return(rewired));
        ON_CALL(deduplicate_rows, deduplicate_rows(_)).WillByDefault([this](const std::vector<cut_row>& rows) {
            if (rows.empty()) return std::vector<example>{};
            return std::vector<example>{rows.front().seen == rewired_seen ? rewired_row : row};
        });
        ON_CALL(collect_candidates, collect_candidates(_, _))
            .WillByDefault(Return(definitions_t{first_candidate, second_candidate}));
        ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(first_candidate));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
    void choose_other() {
        ON_CALL(choose_wires, choose_wires(_)).WillByDefault(Return(other));
    }
};

}

TEST_F(DagWiredSynthesisPerturberTest, AModelWithNoCutIsLeftAloneAndNothingElseIsAsked) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(find_wire_candidates, find_candidates(_)).Times(0);
    EXPECT_CALL(collect_wire_proposals, collect_proposals(_)).Times(0);
    EXPECT_CALL(choose_wires, choose_wires(_)).Times(0);
    EXPECT_CALL(rewire_cut, rewire_cut(_, _)).Times(0);
    EXPECT_CALL(deduplicate_rows, deduplicate_rows(_)).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(choose_candidate, choose_candidate(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(0);
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, TheCutMadeOfTheModelIsRead) {
    const cut different{.expression = &model, .root = 2, .frontier = {4}};
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(dag_cut{.cut = different, .usages = usages}));
    EXPECT_CALL(read_cut, read_cut(different)).WillOnce(Return(traced));
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, ACutNoEvaluationSeesAsksForNoWiresAndIsCooled) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(find_wire_candidates, find_candidates(_)).Times(0);
    EXPECT_CALL(collect_wire_proposals, collect_proposals(_)).Times(0);
    EXPECT_CALL(choose_wires, choose_wires(_)).Times(0);
    EXPECT_CALL(rewire_cut, rewire_cut(_, _)).Times(0);
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, TheCandidatesForAWireAreFoundForTheCutRead) {
    EXPECT_CALL(find_wire_candidates, find_candidates(_)).WillOnce([this](const traced_cut& found_for) {
        EXPECT_EQ(found_for.cut, traced.cut);
        EXPECT_EQ(found_for.region, traced.region);
        return candidates;
    });
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, TheRequestCarriesTheCandidatesTheCutsEdgesAndRowsAndThatItReadsArguments) {
    EXPECT_CALL(collect_wire_proposals, collect_proposals(_)).WillOnce([this](const wire_request& request) {
        EXPECT_EQ(*request.candidates, candidates);
        EXPECT_EQ(*request.current, own);
        EXPECT_EQ(request.rows->size(), 1u);
        EXPECT_EQ(request.rows->front().seen, seen);
        EXPECT_TRUE(request.reads_arguments);
        return proposals_t{own};
    });
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, TheRequestOfACutThatDoesNotReadArgumentsSaysSo) {
    traced.region.reads_arguments = false;
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(collect_wire_proposals, collect_proposals(_)).WillOnce([](const wire_request& request) {
        EXPECT_FALSE(request.reads_arguments);
        return proposals_t{};
    });
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, EveryProposalIsHandedToTheChooser) {
    EXPECT_CALL(choose_wires, choose_wires(Eq(proposals_t{own, other}))).WillOnce(Return(own));
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, NoProposalKeepsTheCutsOwnWires) {
    ON_CALL(collect_wire_proposals, collect_proposals(_)).WillByDefault(Return(proposals_t{}));
    EXPECT_CALL(choose_wires, choose_wires(_)).Times(0);
    EXPECT_CALL(rewire_cut, rewire_cut(_, _)).Times(0);
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(function_signature{.parameter_count = 2},
                                                       Eq(std::vector<example>{row})));
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ChoosingTheCutsOwnWiresRewiresNothing) {
    EXPECT_CALL(rewire_cut, rewire_cut(_, _)).Times(0);
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(function_signature{.parameter_count = 2},
                                                       Eq(std::vector<example>{row})));
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, ACutWrittenOnItsOwnWiresCountsNoWrite) {
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ACutWithItsOwnWiresIsWrittenAsRead) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, usages, first_candidate))
        .WillOnce([this](const traced_cut& written, const std::vector<dag_usage>&,
                         std::shared_ptr<const function_definition>) {
            EXPECT_EQ(written.region.edges, own);
            EXPECT_EQ(written.signature, traced.signature);
            return true;
        });
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, OtherWiresChosenRewireTheCutReadToThem) {
    choose_other();
    EXPECT_CALL(rewire_cut, rewire_cut(_, other)).WillOnce([this](const traced_cut& rewiring, const wires_t&) {
        EXPECT_EQ(rewiring.cut, traced.cut);
        EXPECT_EQ(rewiring.region.edges, own);
        return rewired;
    });
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, ARewiredCutIsCountedOnce) {
    choose_other();
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(1);
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, TheRewiredCutsRowsAreDeduplicated) {
    choose_other();
    EXPECT_CALL(deduplicate_rows, deduplicate_rows(_)).WillOnce([this](const std::vector<cut_row>& rows) {
        EXPECT_EQ(rows.size(), 1u);
        EXPECT_EQ(rows.front().seen, rewired_seen);
        return std::vector<example>{rewired_row};
    });
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, CandidatesAreSynthesizedFromTheRewiredCutsSignatureAndRows) {
    choose_other();
    EXPECT_CALL(collect_candidates, collect_candidates(function_signature{.parameter_count = 3},
                                                       Eq(std::vector<example>{rewired_row})))
        .WillOnce(Return(definitions_t{second_candidate}));
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, TheChooserIsHandedTheRewiredCut) {
    choose_other();
    EXPECT_CALL(choose_candidate, choose_candidate(_, usages, Eq(definitions_t{first_candidate, second_candidate})))
        .WillOnce([](const traced_cut& chosen_for, const std::vector<dag_usage>&, const definitions_t&) {
            EXPECT_EQ(chosen_for.region.edges, (wires_t{5, 6}));
            EXPECT_EQ(chosen_for.signature, function_signature{.parameter_count = 3});
            return std::shared_ptr<const function_definition>{nullptr};
        });
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, TheWriterIsHandedTheRewiredCut) {
    choose_other();
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(second_candidate));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, usages, second_candidate))
        .WillOnce([this](const traced_cut& written, const std::vector<dag_usage>&,
                         std::shared_ptr<const function_definition>) {
            EXPECT_EQ(written.region.edges, other);
            EXPECT_EQ(written.signature, function_signature{.parameter_count = 3});
            EXPECT_EQ(written.rows.front().seen, rewired_seen);
            EXPECT_EQ(written.cut, made);
            return true;
        });
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ARewiredCutThatIsWrittenCountsAWriteAndCoolsNothing) {
    choose_other();
    EXPECT_CALL(increment_written, increment_written()).Times(1);
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, TheRewiringIsCountedBeforeTheWrite) {
    choose_other();
    InSequence order;
    EXPECT_CALL(increment_rewired, increment_rewired());
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillOnce(Return(true));
    EXPECT_CALL(increment_written, increment_written());
    sut.perturb_synthesis(model);
}

TEST_F(DagWiredSynthesisPerturberTest, ARewiredCutTheWriterRefusesCountsNoWriteAndCoolsItsRoot) {
    choose_other();
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(1);
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ARewiredCutKeptAsItIsCountsNoWriteAndCoolsItsRoot) {
    choose_other();
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(1);
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ARewiredCutWithNoCandidateIsCooled) {
    choose_other();
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(choose_candidate, choose_candidate(_, _, _)).Times(0);
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ARewiredCutWhoseRowsDeduplicateToNoneIsCooled) {
    choose_other();
    ON_CALL(deduplicate_rows, deduplicate_rows(_)).WillByDefault(Return(std::vector<example>{}));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, AWrittenCandidateOnTheCutsOwnWiresCoolsNothing) {
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, ACandidateTheWriterRefusesOnTheCutsOwnWiresCoolsItsRoot) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, TheRootOfTheCutMadeIsTheOneCooled) {
    const cut different{.expression = &model, .root = 2, .frontier = {4}};
    traced.cut = different;
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(dag_cut{.cut = different, .usages = usages}));
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_CALL(cool_node, cool_node(2)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagWiredSynthesisPerturberTest, TheUsagesOfTheCutMadeAreHandedToTheChooserAndTheWriter) {
    const std::vector<dag_usage> shared{dag_usage{.parent = 7, .slot = 0}, dag_usage{.parent = 8, .slot = 1}};
    ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(dag_cut{.cut = made, .usages = shared}));
    choose_other();
    EXPECT_CALL(choose_candidate, choose_candidate(_, shared, _)).WillOnce(Return(first_candidate));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, shared, first_candidate)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_synthesis(model));
}
