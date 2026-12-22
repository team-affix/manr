#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_deliberate_synthesis_perturber.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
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
struct MockRewireCut {
    MOCK_METHOD(traced_cut, rewire_cut, (const traced_cut&, const wires_t&), (const));
};
struct MockDeduplicateRows {
    MOCK_METHOD(std::vector<example>, deduplicate_rows, (const std::vector<cut_row>&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(definitions_t, collect_candidates, (const function_signature&, const std::vector<example>&));
};
struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain,
                (const traced_cut&, const std::vector<dag_usage>&, const function_definition&));
};
struct MockAcceptMove {
    MOCK_METHOD(bool, accept_move, (long long));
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

using perturber_t = dag_deliberate_synthesis_perturber<
    NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockFindWireCandidates>, NiceMock<MockCollectWireProposals>,
    NiceMock<MockRewireCut>, NiceMock<MockDeduplicateRows>, NiceMock<MockCollectCandidates>, NiceMock<MockFindGain>,
    NiceMock<MockAcceptMove>, NiceMock<MockTryWriteCandidate>, NiceMock<MockCoolNode>, NiceMock<MockIncrementRewired>,
    NiceMock<MockIncrementWritten>>;

// Two cuts are weighed a move: rooted at 1 (edge 4) and at 2 (edge 7). Each is proposed its own edge and wires 5 and 6;
// rewired, a cut takes three inputs. One candidate is collected from any rows, a reading's own: `own_candidate` from
// a cut read with its own wires, `rewired_candidate` from one rewired. Its gain is the cut's root times ten plus 1 for
// a rewired reading, unless set in `gains`. Every move is accepted and every write succeeds.
struct DagDeliberateSynthesisPerturberTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockFindWireCandidates> find_wire_candidates;
    NiceMock<MockCollectWireProposals> collect_wire_proposals;
    NiceMock<MockRewireCut> rewire_cut;
    NiceMock<MockDeduplicateRows> deduplicate_rows;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockFindGain> find_gain;
    NiceMock<MockAcceptMove> accept_move;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockCoolNode> cool_node;
    NiceMock<MockIncrementRewired> increment_rewired;
    NiceMock<MockIncrementWritten> increment_written;
    perturber_t sut{make_cut,    read_cut,           find_wire_candidates, collect_wire_proposals, rewire_cut,
                    deduplicate_rows, collect_candidates, find_gain,      accept_move,            try_write_candidate,
                    cool_node,   increment_rewired,  increment_written,    2};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    wires_t other{5, 6};
    std::shared_ptr<const function_definition> own_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "own", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> rewired_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "rewired", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::map<std::pair<node_id, bool>, std::optional<long long>> gains;
    size_t made = 0;

    static traced_cut make_traced(node_id root, const wires_t& edges) {
        const example_columns seen{.inputs = columns{.row_count = 1, .bits = {bit_column::pack({true})}},
                                   .output = bit_column::pack({true})};
        return traced_cut{.cut = cut{.expression = nullptr, .root = root, .frontier = edges},
                          .region = cut_region{.interior = {root}, .edges = edges, .reads_arguments = false},
                          .signature = function_signature{.parameter_count = edges.size()},
                          .rows = {cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = seen,
                                           .interior_steps = 1}}};
    }
    static bool is_rewired(const traced_cut& traced) {
        return traced.region.edges.size() == 2;
    }

    void SetUp() override {
        ON_CALL(make_cut, make_cut(_)).WillByDefault([this](expression&) {
            const node_id root = made++ % 2 == 0 ? 1 : 2;
            return std::optional<dag_cut>(dag_cut{.cut = cut{.expression = &model, .root = root, .frontier = {}},
                                                  .usages = usages});
        });
        ON_CALL(read_cut, read_cut(_)).WillByDefault([](const cut& read) {
            return make_traced(read.root, wires_t{read.root == 1 ? node_id{4} : node_id{7}});
        });
        ON_CALL(collect_wire_proposals, collect_proposals(_)).WillByDefault([this](const wire_request& request) {
            return proposals_t{*request.current, other};
        });
        ON_CALL(rewire_cut, rewire_cut(_, _)).WillByDefault([](const traced_cut& traced, const wires_t& wires) {
            return make_traced(traced.cut.root, wires);
        });
        ON_CALL(deduplicate_rows, deduplicate_rows(_)).WillByDefault([](const std::vector<cut_row>& rows) {
            return rows.empty() ? std::vector<example>{} : std::vector<example>{example{.inputs = {}, .output = true}};
        });
        ON_CALL(collect_candidates, collect_candidates(_, _))
            .WillByDefault([this](const function_signature& signature, const std::vector<example>&) {
                return definitions_t{signature.parameter_count == 2 ? rewired_candidate : own_candidate};
            });
        ON_CALL(find_gain, find_gain(_, _, _))
            .WillByDefault([this](const traced_cut& traced, const std::vector<dag_usage>&, const function_definition&) {
                const std::pair<node_id, bool> key{traced.cut.root, is_rewired(traced)};
                if (gains.contains(key)) return gains.at(key);
                return std::optional<long long>(static_cast<long long>(traced.cut.root) * 10 + (key.second ? 1 : 0));
            });
        ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(true));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(DagDeliberateSynthesisPerturberTest, WritesTheBestCandidateOfEveryCutAndWireSetWeighed) {
    EXPECT_CALL(accept_move, accept_move(21)).WillOnce(Return(true));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, Eq(usages), Eq(rewired_candidate)))
        .WillOnce([this](const traced_cut& traced, const std::vector<dag_usage>&,
                         std::shared_ptr<const function_definition>) {
            EXPECT_EQ(traced.cut.root, 2u);
            EXPECT_EQ(traced.region.edges, other);
            return true;
        });
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, WritesACutReadWithItsOwnWiresWhenThatIsBest) {
    gains[{2, true}] = 3;
    gains[{1, true}] = 3;
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, Eq(own_candidate)))
        .WillOnce([](const traced_cut& traced, const std::vector<dag_usage>&,
                     std::shared_ptr<const function_definition>) {
            EXPECT_EQ(traced.cut.root, 2u);
            return true;
        });
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(0);
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, CountsAWrittenRewiredCutAsRewiredAndWritten) {
    EXPECT_CALL(increment_rewired, increment_rewired()).Times(1);
    EXPECT_CALL(increment_written, increment_written()).Times(1);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, ReadsEachWireSetOnceLeavingOutTheCutsOwn) {
    ON_CALL(collect_wire_proposals, collect_proposals(_)).WillByDefault([this](const wire_request& request) {
        return proposals_t{*request.current, other, other};
    });
    EXPECT_CALL(rewire_cut, rewire_cut(_, Eq(other))).Times(2);
    sut.perturb_synthesis(model);
}

TEST_F(DagDeliberateSynthesisPerturberTest, CoolsEveryCutWeighedButTheOneWritten) {
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_CALL(cool_node, cool_node(2)).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, WritesNothingAndCoolsEveryCutWhenTheMoveIsRefused) {
    EXPECT_CALL(accept_move, accept_move(21)).WillOnce(Return(false));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_CALL(cool_node, cool_node(2)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, OffersEvenABestThatAddsNodesToTheAcceptor) {
    for (const node_id root : {node_id{1}, node_id{2}})
        for (const bool rewired : {false, true})
            gains[{root, rewired}] = -static_cast<long long>(root) * 3 - (rewired ? 1 : 0);
    EXPECT_CALL(accept_move, accept_move(-3)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, LeavesOutACandidateWhoseGainCannotBeFound) {
    gains[{2, true}] = std::nullopt;
    EXPECT_CALL(accept_move, accept_move(20)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, AFailedWriteLeavesTheModelUnchangedAndCoolsEveryCut) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_CALL(cool_node, cool_node(_)).Times(2);
    EXPECT_CALL(increment_written, increment_written()).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagDeliberateSynthesisPerturberTest, AModelWithNoCutIsLeftAlone) {
    ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(accept_move, accept_move(_)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}
