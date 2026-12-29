#include <algorithm>
#include <memory>
#include <optional>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_rewrite_lister.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockRewriteLaw {
    MOCK_METHOD(std::optional<dag_rewrite>, rewrite_law, (expression&, node_id, const law&));
};

// The book holds nongrowing laws whose rewrites are params 0 and 1 and growing laws whose rewrites are params 2 and 3.
// A law can be rewritten when its rewrite's param is in `writable` (all four by default); the rewrite made names the
// law by the root of its cut, which is that param.
struct DagRewriteListerTest : public ::testing::Test {
    NiceMock<MockRewriteLaw> rewrite_law;
    law_book laws{.nongrowing = {make_law(0), make_law(1)}, .growing = {make_law(2), make_law(3)}};
    dag_rewrite_lister<NiceMock<MockRewriteLaw>> sut{rewrite_law, laws};
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::vector<size_t> writable{0, 1, 2, 3};

    static law make_law(size_t index) {
        return law{.pattern = term{.content = term::param{.index = 0}},
                   .rewrite = term{.content = term::param{.index = index}}};
    }

    void SetUp() override {
        ON_CALL(rewrite_law, rewrite_law(_, _, _))
            .WillByDefault([this](expression& e, node_id, const law& applied) -> std::optional<dag_rewrite> {
                const size_t index = std::get<term::param>(applied.rewrite.content).index;
                if (std::find(writable.begin(), writable.end(), index) == writable.end()) return std::nullopt;
                return dag_rewrite{.traced = traced_cut{.cut = cut{.expression = &e, .root = index, .frontier = {}},
                                                        .region = cut_region{.interior = {}, .edges = {},
                                                                             .reads_arguments = true},
                                                        .signature = function_signature{.parameter_count = 1},
                                                        .rows = {}},
                                   .usages = {},
                                   .definition = nullptr};
            });
    }

    static std::vector<node_id> roots(const std::vector<dag_rewrite>& rewrites) {
        std::vector<node_id> found;
        for (const dag_rewrite& rewritten : rewrites)
            found.push_back(rewritten.traced.cut.root);
        return found;
    }
};

}

TEST_F(DagRewriteListerTest, EveryLawIsRewrittenAtTheNodeInTheBooksOrder) {
    InSequence order;
    for (size_t index = 0; index < 4; ++index)
        EXPECT_CALL(rewrite_law, rewrite_law(Ref(model), 7, _));
    sut.list_rewrites(model, 7);
}

TEST_F(DagRewriteListerTest, TheRewritesAreKeptApartByWhetherTheirLawGrows) {
    const dag_rewrites listed = sut.list_rewrites(model, 7);
    EXPECT_EQ(roots(listed.nongrowing), (std::vector<node_id>{0, 1}));
    EXPECT_EQ(roots(listed.growing), (std::vector<node_id>{2, 3}));
}

TEST_F(DagRewriteListerTest, ALawThatCannotBeRewrittenIsLeftOut) {
    writable = {1, 2};
    const dag_rewrites listed = sut.list_rewrites(model, 7);
    EXPECT_EQ(roots(listed.nongrowing), (std::vector<node_id>{1}));
    EXPECT_EQ(roots(listed.growing), (std::vector<node_id>{2}));
}
