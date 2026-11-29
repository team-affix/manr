#include <cstdint>
#include <random>
#include <unordered_map>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/best_first_expander.hpp"
#include "infrastructure/derivation_tracer.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "infrastructure/mcts_path_walker.hpp"
#include "infrastructure/mcts_simulator.hpp"
#include "infrastructure/search_record.hpp"
#include "infrastructure/uct_value_manifest.hpp"
#include "infrastructure/value_table.hpp"
#include "infrastructure/visits_table.hpp"

// A reduction that sits behind expansions. Expressions are `g(g(...g(c_k)))`. The rules are:
//   grow:     wrap the expression in one more `g` (cost + 1)
//   step:     c_k -> c_(k+1 mod plateau) at the leaf (same cost: a large plateau at every depth)
//   collapse: at exactly `collapse_depth` g's, the whole expression -> `w` (cost 1)
// Ordering by cost makes best-first walk every plateau before it climbs; probing simulations see the collapse.
namespace {

constexpr uint32_t k_g = 0;
constexpr uint32_t k_w = 1;
constexpr uint32_t k_first_leaf = 2;

struct valley_rules {
    valley_rules(expr_pool& pool, uint32_t plateau, size_t collapse_depth)
        : pool_(pool), plateau_(plateau), collapse_depth_(collapse_depth) {}

    void detect(const expr* e, std::vector<rewrite>& out) {
        size_t depth = 0;
        const expr* leaf = e;
        while (std::get<expr::functor>(leaf->content).id == k_g) {
            leaf = std::get<expr::functor>(leaf->content).args[0];
            ++depth;
        }
        const uint32_t leaf_id = std::get<expr::functor>(leaf->content).id;
        if (leaf_id == k_w)
            return;
        if (depth == collapse_depth_)
            out.push_back([result = pool_.make_functor(k_w, {})]() { return result; });
        out.push_back([result = pool_.make_functor(k_g, {e})]() { return result; });
        const expr* stepped = pool_.make_functor(k_first_leaf + (leaf_id - k_first_leaf + 1) % plateau_, {});
        for (size_t level = 0; level < depth; ++level)
            stepped = pool_.make_functor(k_g, {stepped});
        out.push_back([stepped]() { return stepped; });
    }

    expr_pool& pool_;
    uint32_t plateau_;
    size_t collapse_depth_;
};

using visits_t = monte_carlo::visits_table<uint64_t, std::unordered_map>;
using values_t = monte_carlo::value_table<uint64_t, double, std::unordered_map>;
using uct_t = monte_carlo::uct_value_manifest<
    uint64_t, size_t, double, visits_t, visits_t, values_t, values_t, mcts_path_walker,
    std::vector<size_t>, std::vector<size_t>, std::mt19937>;
using mcts_t = mcts_simulator<valley_rules, expr_cost_measurer, uct_t::chooser_t, uct_t::delta_t, uct_t::terminator_t,
                              search_record, search_record, search_record, search_record, search_record, search_record>;
using best_first_t = best_first_expander<valley_rules, expr_cost_measurer, search_record, search_record, search_record,
                                         search_record, search_record>;

struct MctsValleyIntegrationTest : ::testing::Test {
    expr_pool pool{};
    expr_cost_measurer cost_measurer{};
    valley_rules rules{pool, 10000, 4};
    const expr* initial = pool.make_functor(k_g, {pool.make_functor(k_first_leaf, {})});
    visits_t visits{};
    values_t values{};
    std::mt19937 rng{7};
    uct_t uct{visits, visits, values, values, rng, 0.5, 0};
    search_record record{};
    derivation_tracer<search_record> tracer{record};
};

}

TEST_F(MctsValleyIntegrationTest, ProbingSimulationsFindTheCollapseBehindTheExpansions) {
    mcts_t simulator{rules, cost_measurer, uct.chooser, uct.delta, uct.terminator, record, record, record, record,
                     record, record, initial, 20, 200};
    while (simulator.simulate()) {}
    EXPECT_EQ(record.best(), pool.make_functor(k_w, {}));
    const std::vector<const expr*> derivation = tracer.trace(record.best());
    EXPECT_EQ(derivation.front(), initial);
    EXPECT_EQ(derivation.back(), record.best());
}

// 200 simulations of at most 20 rewrites perform at most 4000 rewrites; best-first gets as many.
TEST_F(MctsValleyIntegrationTest, BestFirstSpendsTheSameBudgetOnThePlateau) {
    best_first_t expander{rules, cost_measurer, record, record, record, record, record, initial, 1000000};
    for (size_t expansion = 0; expansion < 200 * 20; ++expansion)
        expander.expand();
    EXPECT_EQ(record.best(), initial);
}
