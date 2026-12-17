#ifndef DAG_NEIGHBOURHOOD_WARMER_HPP
#define DAG_NEIGHBOURHOOD_WARMER_HPP

#include <cstddef>
#include <set>
#include <unordered_set>
#include <vector>
#include "infrastructure/neighbourhood_warmer.hpp"
#include "infrastructure/reach_store.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// How many nodes one write warms at most, unless the caller says otherwise, so that a node read in many places does
// not warm the whole model.
inline constexpr size_t k_core_default_warm_limit = 64;

// Gives a node of shared syntax just written, and the nodes up to some levels above it through every usage, the most
// heat, nearest first and no more than `limit` of them: a change makes more change likely near it, and a cut rooted
// above it may take it in.
template<typename IGetUsages, typename ISetHeat>
struct dag_neighbourhood_warmer {
    dag_neighbourhood_warmer(IGetUsages& get_usages, ISetHeat& set_heat, size_t depth = k_core_default_warm_depth,
                             size_t limit = k_core_default_warm_limit);
    void warm_neighbourhood(const expression& e, node_id written);
private:
    IGetUsages& get_usages_;
    ISetHeat& set_heat_;
    size_t depth_;
    size_t limit_;
};

#define DAG_NEIGHBOURHOOD_WARMER_TEMPLATE template<typename IGetUsages, typename ISetHeat>
#define DAG_NEIGHBOURHOOD_WARMER dag_neighbourhood_warmer<IGetUsages, ISetHeat>

DAG_NEIGHBOURHOOD_WARMER_TEMPLATE
DAG_NEIGHBOURHOOD_WARMER::dag_neighbourhood_warmer(IGetUsages& get_usages, ISetHeat& set_heat, size_t depth,
                                                   size_t limit)
    : get_usages_(get_usages)
    , set_heat_(set_heat)
    , depth_(depth)
    , limit_(limit) {}

DAG_NEIGHBOURHOOD_WARMER_TEMPLATE
void DAG_NEIGHBOURHOOD_WARMER::warm_neighbourhood(const expression&, node_id written) {
    std::unordered_set<node_id> warmed{written};
    std::vector<node_id> level{written};
    for (size_t height = 0; height <= depth_ && !level.empty(); ++height) {
        std::vector<node_id> above;
        for (const node_id id : level) {
            set_heat_.set_heat(id, k_core_max_heat);
            for (const dag_usage& usage : get_usages_.get_usages(id)) {
                const bool room = warmed.size() < limit_;
                if (!room) break;
                if (!usage.parent.has_value()) continue;
                if (!warmed.insert(usage.parent.value()).second) continue;
                above.push_back(usage.parent.value());
            }
        }
        level = std::move(above);
    }
}

#undef DAG_NEIGHBOURHOOD_WARMER_TEMPLATE
#undef DAG_NEIGHBOURHOOD_WARMER

#endif
