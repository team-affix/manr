#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/law_applier.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetNode {
    MOCK_METHOD((std::pair<expression*, node_id>), get_node, (size_t), (const));
};
struct MockMatchLaw {
    MOCK_METHOD(std::optional<law_match>, match_law, (expression&, node_id, const law&), (const));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&), (const));
};
struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&), (const));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain, (const traced_cut&, const function_definition&));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate, (const traced_cut&, std::shared_ptr<const function_definition>));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using law_applier_t =
    law_applier<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockMatchLaw>, NiceMock<MockReadCut>,
                NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>,
                NiceMock<MockFindGain>, NiceMock<MockTryWriteCandidate>, NiceMock<MockDraw>>;

// The model holds nodes 1 and 2 and calls a helper holding nodes 5 and 6; the store lists them in `listed`, in that
// order, so a draw out of 4 picks one. The law matches at the nodes in `matching` (2 and 5 by default), each match a
// cut rooted at its node whose rewrite is the param numbered as the node. By default the draws pick node 2. The cut
// read takes two bits; the rewrite is written to `written`, made into `rewritten`, named "r0". Every rewrite has a
// gain (it can be inlined) unless its cut is rooted at a node in `uninlinable` (none by default).
struct LawApplierTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockMatchLaw> match_law;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockFindGain> find_gain;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockDraw> draw;
    law_applier_t sut{get_node_count, get_node,  match_law, read_cut,            write_terms,
                      make_definition, make_name, find_gain, try_write_candidate, draw};

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 2,
                     .roots = {2},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = not_definition, .children = {1}}}}}};
    expression helper{.parameter_count = 1,
                      .roots = {6},
                      .nodes = {{5, node{.content = node::param{.index = 0}}},
                                {6, node{.content = node::call{.definition = not_definition, .children = {5}}}}}};
    law applied{.pattern = term{.content = term::param{.index = 0}}, .rewrite = term{.content = term::param{.index = 0}}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 1}, {&model, 2}, {&helper, 5}, {&helper, 6}};
    std::set<node_id> matching{2, 5};
    std::set<node_id> uninlinable{};
    std::shared_ptr<expression> written =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> rewritten = std::make_shared<const function_definition>(
        function_definition{.name = "r0", .parameter_count = 2, .callable = {}, .expression = written});

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_node, get_node(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(match_law, match_law(_, _, _))
            .WillByDefault([this](expression& e, node_id id, const law&) -> std::optional<law_match> {
                if (!matching.contains(id)) return std::nullopt;
                return law_match{.cut = cut{.expression = &e, .root = id, .frontier = {}},
                                 .rewrite = term{.content = term::param{.index = id}}};
            });
        ON_CALL(read_cut, read_cut(_)).WillByDefault([](const cut& read) {
            return traced_cut{.cut = read,
                              .region = cut_region{.interior = {read.root}, .edges = {}, .reads_arguments = true},
                              .signature = function_signature{.parameter_count = 2},
                              .rows = {}};
        });
        ON_CALL(draw, draw(_)).WillByDefault(Return(1));
        ON_CALL(write_terms, write_terms(_, _)).WillByDefault(Return(written));
        ON_CALL(make_name, make_name()).WillByDefault(Return("r0"));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(rewritten));
        ON_CALL(find_gain, find_gain(_, _))
            .WillByDefault([this](const traced_cut& traced, const function_definition&) -> std::optional<long long> {
                if (uninlinable.contains(traced.cut.root)) return std::nullopt;
                return 0;
            });
        ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(LawApplierTest, TheDefaultMaxTriesIsTwoHundredFiftySix) {
    EXPECT_EQ(k_core_default_max_law_tries, 256u);
}

TEST_F(LawApplierTest, AnEmptyStoreReturnsFalseAndDrawsNothing) {
    listed.clear();
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(get_node, get_node(_)).Times(0);
    EXPECT_CALL(match_law, match_law(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, ANodeIsDrawnUniformlyOutOfEveryListedNode) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2));
    EXPECT_CALL(get_node, get_node(2)).WillOnce(Return(std::pair<expression*, node_id>{&helper, 5}));
    EXPECT_CALL(read_cut, read_cut(cut{.expression = &helper, .root = 5, .frontier = {}}));
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, TheLawIsMatchedAtTheDrawnNodeInItsExpression) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(3)).WillOnce(Return(1));
    EXPECT_CALL(match_law, match_law(Ref(helper), 6, Ref(applied))).Times(1);
    EXPECT_CALL(match_law, match_law(Ref(model), 2, Ref(applied))).Times(1);
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, NodesAreDrawnAgainUntilTheLawMatches) {
    InSequence order;
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0));
    EXPECT_CALL(match_law, match_law(Ref(model), 1, _));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(3));
    EXPECT_CALL(match_law, match_law(Ref(helper), 6, _));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2));
    EXPECT_CALL(match_law, match_law(Ref(helper), 5, _));
    EXPECT_CALL(read_cut, read_cut(cut{.expression = &helper, .root = 5, .frontier = {}}));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).WillOnce(Return(true));
    EXPECT_TRUE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, NoMatchInTheTriesReturnsFalseAfterExactlyMaxTriesDrawsAndWritesNothing) {
    matching.clear();
    EXPECT_CALL(draw, draw(4)).Times(256).WillRepeatedly(Return(0));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, AChosenMaxTriesBoundsTheDraws) {
    law_applier_t limited{get_node_count,  get_node,  match_law, read_cut,            write_terms,
                          make_definition, make_name, find_gain, try_write_candidate, draw, 3};
    InSequence order;
    EXPECT_CALL(draw, draw(4)).Times(3).WillRepeatedly(Return(0));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(limited.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, AMatchOnTheLastTryIsWritten) {
    law_applier_t limited{get_node_count,  get_node,  match_law, read_cut,            write_terms,
                          make_definition, make_name, find_gain, try_write_candidate, draw, 3};
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0)).WillOnce(Return(3)).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).WillOnce(Return(true));
    EXPECT_TRUE(limited.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, TheFirstMatchIsTheOneWrittenAndNoMoreNodesAreDrawn) {
    EXPECT_CALL(draw, draw(4)).Times(1).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(1).WillOnce(Return(false));
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, TheChosenRewriteIsWrittenOverTheCutsParameterCount) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2));
    EXPECT_CALL(write_terms, write_terms(2, _)).WillOnce([this](size_t, const std::vector<term>& terms) {
        EXPECT_EQ(terms.size(), 1u);
        EXPECT_EQ(std::get<term::param>(terms[0].content).index, 5u);
        return written;
    });
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, TheWrittenRewriteIsMadeADefinitionNamedByTheNameMaker) {
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("r7"));
    EXPECT_CALL(make_definition, make_definition(std::string("r7"), written)).WillOnce(Return(rewritten));
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, TheDefinitionIsTriedInTheReadCutsPlace) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, rewritten))
        .WillOnce([this](const traced_cut& tried, std::shared_ptr<const function_definition>) {
            EXPECT_EQ(tried.cut, (cut{.expression = &helper, .root = 5, .frontier = {}}));
            EXPECT_EQ(tried.signature, function_signature{.parameter_count = 2});
            return true;
        });
    EXPECT_TRUE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, ARewriteTheWriterRefusesReturnsFalse) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, TheMatchIsReadThenWrittenThenMadeThenWeighedThenTried) {
    InSequence order;
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(1));
    EXPECT_CALL(read_cut, read_cut(_));
    EXPECT_CALL(write_terms, write_terms(_, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition(_, _)).WillOnce(Return(rewritten));
    EXPECT_CALL(find_gain, find_gain(_, _));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).WillOnce(Return(true));
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, TheGainOfTheRewriteIsFoundForTheReadCut) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2));
    EXPECT_CALL(find_gain, find_gain(_, Ref(*rewritten)))
        .WillOnce([this](const traced_cut& weighed, const function_definition&) {
            EXPECT_EQ(weighed.cut, (cut{.expression = &helper, .root = 5, .frontier = {}}));
            return std::optional<long long>(-2);
        });
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, ARewriteThatGrowsTheModelIsStillTried) {
    ON_CALL(find_gain, find_gain(_, _)).WillByDefault(Return(std::optional<long long>(-5)));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, rewritten)).WillOnce(Return(true));
    EXPECT_TRUE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, APlaceWhoseRewriteCannotBeInlinedIsNoMatchAndNodesAreDrawnAgain) {
    uninlinable.insert(2);
    InSequence order;
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(1));
    EXPECT_CALL(match_law, match_law(Ref(model), 2, _));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2));
    EXPECT_CALL(match_law, match_law(Ref(helper), 5, _));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _))
        .WillOnce([](const traced_cut& tried, std::shared_ptr<const function_definition>) {
            EXPECT_EQ(tried.cut.root, 5u);
            return true;
        });
    EXPECT_TRUE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, WhenNoMatchedPlaceCanBeInlinedNothingIsWrittenAfterMaxTries) {
    uninlinable = {2, 5};
    EXPECT_CALL(draw, draw(4)).Times(256).WillRepeatedly(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}
