#include <memory>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/law_applier.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindExpressions {
    MOCK_METHOD(std::vector<expression*>, find_expressions, (expression&, const std::vector<node_id>&), (const));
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
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, std::shared_ptr<const function_definition>, expression&));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The model holds nodes 1 and 2 and calls a helper holding nodes 5 and 6. The law matches at the nodes in `matching`
// (2 and 5 by default), each match a cut rooted at its node whose rewrite is the param numbered as the node. The cut
// read takes two bits; the rewrite is written to `written`, made into `rewritten`, named "r0".
struct LawApplierTest : public ::testing::Test {
    NiceMock<MockFindExpressions> find_expressions;
    NiceMock<MockMatchLaw> match_law;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockDraw> draw;
    law_applier<NiceMock<MockFindExpressions>, NiceMock<MockMatchLaw>, NiceMock<MockReadCut>,
                NiceMock<MockWriteTerms>, NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>,
                NiceMock<MockTryWriteCandidate>, NiceMock<MockDraw>>
        sut{find_expressions, match_law, read_cut, write_terms, make_definition, make_name, try_write_candidate, draw};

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
    std::set<node_id> matching{2, 5};
    std::shared_ptr<expression> written =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> rewritten = std::make_shared<const function_definition>(
        function_definition{.name = "r0", .parameter_count = 2, .callable = {}, .expression = written});

    void SetUp() override {
        ON_CALL(find_expressions, find_expressions(_, _))
            .WillByDefault(Return(std::vector<expression*>{&model, &helper}));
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
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
        ON_CALL(write_terms, write_terms(_, _)).WillByDefault(Return(written));
        ON_CALL(make_name, make_name()).WillByDefault(Return("r0"));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(rewritten));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(LawApplierTest, TheExpressionsSearchedAreTheModelAndEveryHelperWithNothingIgnored) {
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), Eq(std::vector<node_id>{})))
        .WillOnce(Return(std::vector<expression*>{&model, &helper}));
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, TheLawIsMatchedAtEveryNodeOfEveryExpression) {
    EXPECT_CALL(match_law, match_law(Ref(model), 1, Ref(applied))).Times(1);
    EXPECT_CALL(match_law, match_law(Ref(model), 2, Ref(applied))).Times(1);
    EXPECT_CALL(match_law, match_law(Ref(helper), 5, Ref(applied))).Times(1);
    EXPECT_CALL(match_law, match_law(Ref(helper), 6, Ref(applied))).Times(1);
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, NoMatchReturnsFalseAndWritesNothing) {
    matching.clear();
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(write_terms, write_terms(_, _)).Times(0);
    EXPECT_CALL(make_definition, make_definition(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, OneMatchIsDrawnUniformlyAmongEveryMatch) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(read_cut, read_cut(cut{.expression = &helper, .root = 5, .frontier = {}}));
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, MatchesAreDrawnFromInTheOrderTheyWereFound) {
    matching = {1, 2, 6};
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(0));
    EXPECT_CALL(read_cut, read_cut(cut{.expression = &model, .root = 1, .frontier = {}}));
    sut.try_apply_law(model, applied);
}

TEST_F(LawApplierTest, TheChosenRewriteIsWrittenOverTheCutsParameterCount) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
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

TEST_F(LawApplierTest, TheDefinitionIsTriedInTheReadCutsPlaceInTheModel) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, rewritten, Ref(model)))
        .WillOnce([this](const traced_cut& tried, std::shared_ptr<const function_definition>, expression&) {
            EXPECT_EQ(tried.cut, (cut{.expression = &helper, .root = 5, .frontier = {}}));
            EXPECT_EQ(tried.signature, function_signature{.parameter_count = 2});
            return true;
        });
    EXPECT_TRUE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, ARewriteTheWriterRefusesReturnsFalse) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(LawApplierTest, TheMatchIsReadThenWrittenThenMadeThenTried) {
    InSequence order;
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(read_cut, read_cut(_));
    EXPECT_CALL(write_terms, write_terms(_, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition(_, _)).WillOnce(Return(rewritten));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillOnce(Return(true));
    sut.try_apply_law(model, applied);
}
