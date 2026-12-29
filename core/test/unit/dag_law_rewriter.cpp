#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_law_rewriter.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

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
struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain,
                (const traced_cut&, const std::vector<dag_usage>&, const function_definition&));
};

// The model holds node 1 and 2 = not(1). The law matches at the nodes in `matching` (2 by default), each match a cut
// rooted at its node whose rewrite is the param numbered as the node. The cut read takes two bits; the rewrite is
// written to `written`, made into `rewritten`, named "r0". Every rewrite has a gain (it can be written) unless its cut
// is rooted at a node in `unwritable` (none by default). Each node is used in `usages`, two slots of node 9.
struct DagLawRewriterTest : public ::testing::Test {
    NiceMock<MockMatchLaw> match_law;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockFindGain> find_gain;
    dag_law_rewriter<NiceMock<MockMatchLaw>, NiceMock<MockReadCut>, NiceMock<MockWriteTerms>,
                     NiceMock<MockMakeDefinition>, NiceMock<MockMakeName>, NiceMock<MockGetUsages>,
                     NiceMock<MockFindGain>>
        sut{match_law, read_cut, write_terms, make_definition, make_name, get_usages, find_gain};
    std::set<dag_usage> usages{dag_usage{.parent = 9, .slot = 0}, dag_usage{.parent = 9, .slot = 1}};

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 2,
                     .roots = {2},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = not_definition, .children = {1}}}}}};
    law applied{.pattern = term{.content = term::param{.index = 0}},
                .rewrite = term{.content = term::param{.index = 0}}};
    std::set<node_id> matching{2};
    std::set<node_id> unwritable{};
    std::shared_ptr<expression> written =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> rewritten = std::make_shared<const function_definition>(
        function_definition{.name = "r0", .parameter_count = 2, .callable = {}, .expression = written});

    void SetUp() override {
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
        ON_CALL(write_terms, write_terms(_, _)).WillByDefault(Return(written));
        ON_CALL(make_name, make_name()).WillByDefault(Return("r0"));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(rewritten));
        ON_CALL(get_usages, get_usages(_)).WillByDefault(ReturnRef(usages));
        ON_CALL(find_gain, find_gain(_, _, _))
            .WillByDefault([this](const traced_cut& traced, const std::vector<dag_usage>&,
                                  const function_definition&) -> std::optional<long long> {
                if (unwritable.contains(traced.cut.root)) return std::nullopt;
                return 0;
            });
    }
};

}

TEST_F(DagLawRewriterTest, TheLawIsMatchedAtTheNodeInItsExpression) {
    EXPECT_CALL(match_law, match_law(Ref(model), 2, Ref(applied)));
    sut.rewrite_law(model, 2, applied);
}

TEST_F(DagLawRewriterTest, NoMatchGivesNothingAndReadsNothing) {
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_FALSE(sut.rewrite_law(model, 1, applied).has_value());
}

TEST_F(DagLawRewriterTest, TheRewriteIsWrittenOverTheCutsParameterCount) {
    EXPECT_CALL(write_terms, write_terms(2, _)).WillOnce([this](size_t, const std::vector<term>& terms) {
        EXPECT_EQ(terms.size(), 1u);
        EXPECT_EQ(std::get<term::param>(terms[0].content).index, 2u);
        return written;
    });
    sut.rewrite_law(model, 2, applied);
}

TEST_F(DagLawRewriterTest, TheWrittenRewriteIsMadeADefinitionNamedByTheNameMaker) {
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("r7"));
    EXPECT_CALL(make_definition, make_definition(std::string("r7"), written)).WillOnce(Return(rewritten));
    sut.rewrite_law(model, 2, applied);
}

TEST_F(DagLawRewriterTest, TheMatchIsReadThenWrittenThenMadeThenWeighed) {
    InSequence order;
    EXPECT_CALL(read_cut, read_cut(_));
    EXPECT_CALL(write_terms, write_terms(_, _)).WillOnce(Return(written));
    EXPECT_CALL(make_definition, make_definition(_, _)).WillOnce(Return(rewritten));
    EXPECT_CALL(find_gain, find_gain(_, _, _));
    sut.rewrite_law(model, 2, applied);
}

TEST_F(DagLawRewriterTest, TheRewriteIsWeighedForTheReadCutOverEveryUsageOfTheMatchedNode) {
    const std::vector<dag_usage> every(usages.begin(), usages.end());
    EXPECT_CALL(get_usages, get_usages(2));
    EXPECT_CALL(find_gain, find_gain(_, every, Ref(*rewritten)))
        .WillOnce([this](const traced_cut& weighed, const std::vector<dag_usage>&, const function_definition&) {
            EXPECT_EQ(weighed.cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
            return std::optional<long long>(-2);
        });
    sut.rewrite_law(model, 2, applied);
}

TEST_F(DagLawRewriterTest, ARewriteThatCannotBeWrittenIsNothing) {
    unwritable.insert(2);
    EXPECT_FALSE(sut.rewrite_law(model, 2, applied).has_value());
}

TEST_F(DagLawRewriterTest, ARewriteThatGrowsTheModelIsStillGiven) {
    ON_CALL(find_gain, find_gain(_, _, _)).WillByDefault(Return(std::optional<long long>(-5)));
    EXPECT_TRUE(sut.rewrite_law(model, 2, applied).has_value());
}

TEST_F(DagLawRewriterTest, TheRewriteHoldsTheReadCutEveryUsageOfTheNodeAndTheDefinition) {
    const std::optional<dag_rewrite> given = sut.rewrite_law(model, 2, applied);
    EXPECT_EQ(given.value().traced.cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
    EXPECT_EQ(given.value().usages, std::vector<dag_usage>(usages.begin(), usages.end()));
    EXPECT_EQ(given.value().definition, rewritten);
}
