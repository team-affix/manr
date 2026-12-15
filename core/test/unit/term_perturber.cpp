#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/term_perturber.hpp"
#include "value_objects/term.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindCuts {
    MOCK_METHOD(std::vector<cut>, find_cuts, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockMakeTerm {
    MOCK_METHOD(term, make_term, (size_t));
};
struct MockWriteTerms {
    MOCK_METHOD(std::shared_ptr<expression>, write_terms, (size_t, const std::vector<term>&));
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, std::shared_ptr<const function_definition>, expression&));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The model has three cuts, rooted at 1, 2 and 3; the draw picks the second. The cut read has two inputs and one row.
// The term made reads input 1, and is written as `written`, defined as `candidate`.
struct TermPerturberTest : public ::testing::Test {
    NiceMock<MockFindCuts> find_cuts;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockMakeTerm> make_term;
    NiceMock<MockWriteTerms> write_terms;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockDraw> draw;
    term_perturber<NiceMock<MockFindCuts>, NiceMock<MockReadCut>, NiceMock<MockMakeTerm>, NiceMock<MockWriteTerms>,
                   NiceMock<MockMakeDefinition>, NiceMock<MockTryWriteCandidate>, NiceMock<MockDraw>>
        sut{find_cuts, read_cut, make_term, write_terms, make_definition, try_write_candidate, draw};

    expression model{.parameter_count = 2, .roots = {1}, .nodes = {}};
    std::vector<cut> cuts{cut{.expression = &model, .root = 1, .frontier = {}},
                          cut{.expression = &model, .root = 2, .frontier = {}},
                          cut{.expression = &model, .root = 3, .frontier = {}}};
    traced_cut traced{.cut = cuts[1],
                      .region = cut_region{.interior = {2}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 2},
                      .rows = {cut_row{.evaluation = nullptr,
                                       .trace_record = nullptr,
                                       .example = example{.inputs = {true, false}, .output = false},
                                       .interior_steps = 1}}};
    std::shared_ptr<expression> written =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {50}, .nodes = {}});
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "term", .parameter_count = 2, .callable = {}, .expression = written});

    void SetUp() override {
        ON_CALL(find_cuts, find_cuts(_)).WillByDefault(Return(cuts));
        ON_CALL(draw, draw(_)).WillByDefault(Return(1));
        ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
        ON_CALL(make_term, make_term(_)).WillByDefault(Return(term{.content = term::param{.index = 1}}));
        ON_CALL(write_terms, write_terms(_, _)).WillByDefault(Return(written));
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(Return(candidate));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(TermPerturberTest, AModelWithNoCutIsLeftAlone) {
    EXPECT_CALL(find_cuts, find_cuts(Ref(model))).WillOnce(Return(std::vector<cut>{}));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_term(model));
}

TEST_F(TermPerturberTest, TheCutDrawnAmongTheModelsCutsIsRead) {
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(1));
    EXPECT_CALL(read_cut, read_cut(cuts[1])).WillOnce(Return(traced));
    sut.perturb_term(model);
}

TEST_F(TermPerturberTest, ACutNoEvaluationSeesIsLeftAlone) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(make_term, make_term(_)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_term(model));
}

TEST_F(TermPerturberTest, ATermOverTheCutsInputsIsWrittenAsOneRootAndDefinedAsATerm) {
    EXPECT_CALL(make_term, make_term(2)).WillOnce(Return(term{.content = term::param{.index = 1}}));
    EXPECT_CALL(write_terms, write_terms(2, _)).WillOnce([this](size_t, const std::vector<term>& roots) {
        EXPECT_EQ(roots.size(), 1u);
        EXPECT_EQ(std::get<term::param>(roots.at(0).content).index, 1u);
        return written;
    });
    EXPECT_CALL(make_definition, make_definition(std::string("term"), written)).WillOnce(Return(candidate));
    sut.perturb_term(model);
}

TEST_F(TermPerturberTest, TheTermIsTriedInTheCutsPlaceAndWhetherItWasWrittenIsReturned) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, candidate, Ref(model)))
        .WillOnce([this](const traced_cut& tried, std::shared_ptr<const function_definition>, expression&) {
            EXPECT_EQ(tried.cut, traced.cut);
            return true;
        });
    EXPECT_TRUE(sut.perturb_term(model));
}

TEST_F(TermPerturberTest, ATermTheWriterRefusesLeavesTheModelUnchanged) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_term(model));
}
