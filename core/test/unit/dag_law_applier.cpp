#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_law_applier.hpp"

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
struct MockRewriteLaw {
    MOCK_METHOD(std::optional<dag_rewrite>, rewrite_law, (expression&, node_id, const law&));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, std::shared_ptr<const function_definition>));
};
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

using law_applier_t = dag_law_applier<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockRewriteLaw>,
                                      NiceMock<MockTryWriteCandidate>, NiceMock<MockChoose>>;

// The store lists nodes 1 and 2 of the model and 5 and 6 of a helper, in that order. The law can be rewritten at the
// nodes in `rewritable` (2 and 5 by default), each rewrite a cut rooted at its node, taking two usages of node 9. By
// default the choices pick node 2, and every write is taken.
struct DagLawApplierTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockRewriteLaw> rewrite_law;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockChoose> choose;
    law_applier_t sut{get_node_count, get_node, rewrite_law, try_write_candidate, choose};

    expression model{.parameter_count = 2, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
    law applied{.pattern = term{.content = term::param{.index = 0}},
                .rewrite = term{.content = term::param{.index = 0}}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 1}, {&model, 2}, {&helper, 5}, {&helper, 6}};
    std::set<node_id> rewritable{2, 5};
    std::vector<dag_usage> usages{dag_usage{.parent = 9, .slot = 0}, dag_usage{.parent = 9, .slot = 1}};
    std::shared_ptr<const function_definition> rewritten = std::make_shared<const function_definition>(
        function_definition{.name = "r0", .parameter_count = 2, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_node, get_node(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(rewrite_law, rewrite_law(_, _, _))
            .WillByDefault([this](expression& e, node_id id, const law&) -> std::optional<dag_rewrite> {
                if (!rewritable.contains(id)) return std::nullopt;
                return dag_rewrite{.traced = traced_cut{.cut = cut{.expression = &e, .root = id, .frontier = {}},
                                                        .region = cut_region{.interior = {id}, .edges = {},
                                                                             .reads_arguments = true},
                                                        .signature = function_signature{.parameter_count = 2},
                                                        .rows = {}},
                                   .usages = usages,
                                   .definition = rewritten};
            });
        ON_CALL(choose, choose(_)).WillByDefault(Return(1));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(DagLawApplierTest, TheDefaultMaxTriesIsTwoHundredFiftySix) {
    EXPECT_EQ(k_core_default_max_law_tries, 256u);
}

TEST_F(DagLawApplierTest, AnEmptyStoreReturnsFalseAndChoosesNothing) {
    listed.clear();
    EXPECT_CALL(choose, choose(_)).Times(0);
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(DagLawApplierTest, ANodeIsChosenUniformlyAmongEveryListedNodeAndTheLawRewrittenThereInItsExpression) {
    EXPECT_CALL(choose, choose(choice_options{.count = 4, .weights = {}})).WillOnce(Return(2));
    EXPECT_CALL(rewrite_law, rewrite_law(Ref(helper), 5, Ref(applied)));
    sut.try_apply_law(model, applied);
}

TEST_F(DagLawApplierTest, NodesAreChosenAgainUntilTheLawCanBeRewritten) {
    InSequence order;
    EXPECT_CALL(choose, choose(_)).WillOnce(Return(0));
    EXPECT_CALL(rewrite_law, rewrite_law(Ref(model), 1, _));
    EXPECT_CALL(choose, choose(_)).WillOnce(Return(3));
    EXPECT_CALL(rewrite_law, rewrite_law(Ref(helper), 6, _));
    EXPECT_CALL(choose, choose(_)).WillOnce(Return(2));
    EXPECT_CALL(rewrite_law, rewrite_law(Ref(helper), 5, _));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillOnce(Return(true));
    EXPECT_TRUE(sut.try_apply_law(model, applied));
}

TEST_F(DagLawApplierTest, NoRewriteInTheTriesReturnsFalseAfterExactlyMaxTriesChoicesAndWritesNothing) {
    rewritable.clear();
    EXPECT_CALL(choose, choose(_)).Times(256).WillRepeatedly(Return(0));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}

TEST_F(DagLawApplierTest, AChosenMaxTriesBoundsTheChoices) {
    law_applier_t limited{get_node_count, get_node, rewrite_law, try_write_candidate, choose, 3};
    EXPECT_CALL(choose, choose(_)).Times(3).WillRepeatedly(Return(0));
    EXPECT_FALSE(limited.try_apply_law(model, applied));
}

TEST_F(DagLawApplierTest, TheFirstRewriteIsTriedOverItsUsagesAndNoMoreNodesAreChosen) {
    EXPECT_CALL(choose, choose(_)).Times(1).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, usages, rewritten))
        .WillOnce([this](const traced_cut& tried, const std::vector<dag_usage>&,
                         std::shared_ptr<const function_definition>) {
            EXPECT_EQ(tried.cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
            return false;
        });
    EXPECT_FALSE(sut.try_apply_law(model, applied));
}
