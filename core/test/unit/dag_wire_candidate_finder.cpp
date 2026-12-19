#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_wire_candidate_finder.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

using ids_t = std::vector<node_id>;

struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};

// The expression has nodes 1 to 9, none of them used unless a test says so. The cut is rooted at 2 with 3 inside it
// and 4 on its frontier.
struct DagWireCandidateFinderTest : public ::testing::Test {
    NiceMock<MockGetUsages> get_usages;
    dag_wire_candidate_finder<NiceMock<MockGetUsages>> sut{get_usages};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    std::map<node_id, std::set<dag_usage>> usages;
    traced_cut traced{.cut = cut{.expression = &model, .root = 2, .frontier = {4}},
                      .region = cut_region{.interior = {2, 3}, .edges = {4}, .reads_arguments = false},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {}};

    void SetUp() override {
        for (node_id id = 1; id <= 9; ++id) add_node(id);
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages[id];
        });
    }
    void add_node(node_id id) {
        model.nodes.emplace(id, node{.content = node::param{.index = 0}});
    }
    void use(node_id used, node_id parent, size_t slot) {
        usages[used].insert(dag_usage{.parent = parent, .slot = slot});
    }
};

}

TEST_F(DagWireCandidateFinderTest, EveryNodeOutsideTheCutIsACandidateWhenTheRootIsUsedByNone) {
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, TheRootIsNoCandidate) {
    traced.region.interior = {2};
    traced.cut.frontier = {};
    traced.region.edges = {};
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 3, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, TheRootIsNoCandidateEvenWhenTheInteriorDoesNotListIt) {
    traced.region.interior = {3};
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, EveryInteriorNodeIsNoCandidate) {
    traced.region.interior = {2, 3, 5, 8};
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 6, 7, 9}));
}

TEST_F(DagWireCandidateFinderTest, TheFrontierIsAmongTheCandidates) {
    traced.cut.frontier = {4, 6};
    traced.region.edges = {4, 6};
    const ids_t candidates = sut.find_candidates(traced);
    EXPECT_NE(std::find(candidates.begin(), candidates.end(), 4), candidates.end());
    EXPECT_NE(std::find(candidates.begin(), candidates.end(), 6), candidates.end());
}

TEST_F(DagWireCandidateFinderTest, TheRootsParentIsNoCandidate) {
    use(2, 1, 0);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, EveryAncestorOfTheRootUpManyLevelsIsNoCandidate) {
    use(2, 5, 1);
    use(5, 6, 0);
    use(6, 7, 0);
    use(7, 1, 2);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{4, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, EveryParentOfASharedRootIsNoCandidate) {
    use(2, 5, 0);
    use(2, 6, 1);
    use(2, 7, 0);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, AnAncestorReachedByTwoPathsIsExcludedOnceAndItsOwnAncestorsToo) {
    use(2, 5, 0);
    use(2, 6, 0);
    use(5, 7, 0);
    use(6, 7, 1);
    use(7, 8, 0);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 9}));
}

TEST_F(DagWireCandidateFinderTest, AnAncestorThatUsesTheRootTwiceIsNoCandidate) {
    use(2, 5, 0);
    use(2, 5, 1);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, AUsageInAnExpressionRootSlotAddsNoAncestor) {
    usages[2].insert(dag_usage{.parent = std::nullopt, .slot = 0});
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, AnAncestorThatIsAlsoAnExpressionRootIsNoCandidateAndStopsTheWalkThereOnly) {
    use(2, 5, 0);
    usages[5].insert(dag_usage{.parent = std::nullopt, .slot = 0});
    use(5, 6, 1);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, ANodeThatUsesAFrontierNodeButNotTheRootIsACandidate) {
    use(4, 2, 0);
    use(4, 7, 0);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, ADescendantOfAFrontierNodeIsACandidate) {
    // 4 calls 8, which calls 9: both are under the frontier and outside the cut.
    use(8, 4, 0);
    use(9, 8, 0);
    use(4, 2, 0);
    const ids_t candidates = sut.find_candidates(traced);
    EXPECT_EQ(candidates, (ids_t{1, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, ANodeThatUsesAnInteriorNodeButNotTheRootIsACandidate) {
    use(3, 2, 0);
    use(3, 6, 0);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{1, 4, 5, 6, 7, 8, 9}));
}

TEST_F(DagWireCandidateFinderTest, AnUnrelatedNodeIsACandidate) {
    use(2, 1, 0);
    use(9, 8, 0);
    const ids_t candidates = sut.find_candidates(traced);
    EXPECT_NE(std::find(candidates.begin(), candidates.end(), 8), candidates.end());
    EXPECT_NE(std::find(candidates.begin(), candidates.end(), 9), candidates.end());
}

TEST_F(DagWireCandidateFinderTest, TheCandidatesAreInTheOrderOfTheirIds) {
    model.nodes.clear();
    for (const node_id id : {40, 7, 23, 2, 15, 31, 3, 4}) add_node(id);
    use(2, 31, 0);
    EXPECT_EQ(sut.find_candidates(traced), (ids_t{4, 7, 15, 23, 40}));
}

TEST_F(DagWireCandidateFinderTest, AnExpressionOfTheCutAloneHasNoCandidate) {
    model.nodes.clear();
    add_node(2);
    add_node(3);
    traced.cut.frontier = {};
    traced.region.edges = {};
    EXPECT_TRUE(sut.find_candidates(traced).empty());
}

TEST_F(DagWireCandidateFinderTest, TheUsagesAreWalkedUpFromTheRoot) {
    EXPECT_CALL(get_usages, get_usages(2));
    sut.find_candidates(traced);
}
