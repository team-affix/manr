#ifndef DAG_NODE_MERGER_HPP
#define DAG_NODE_MERGER_HPP

#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Points usages of a node of shared syntax at another node of its expression whose bits equal it in every evaluation,
// with no evaluation: the one rule already holds. Whatever is left unused is freed, and in every evaluation the freed
// nodes' records go; each evaluation's trace record then takes the steps of the records gone fewer: they are counted,
// never the whole trace. The freed nodes' keys go, and the node now used, and the nodes above it, are warmed.
template<typename IRedirectUsages, typename IWarmNeighbourhood, typename IUnindexColumns, typename IDropRecords,
         typename ICountSteps, typename IGetSteps, typename ISetSteps>
struct dag_node_merger {
    dag_node_merger(IRedirectUsages& redirect_usages, IWarmNeighbourhood& warm_neighbourhood,
                    IUnindexColumns& unindex_columns, IDropRecords& drop_records, ICountSteps& count_steps,
                    IGetSteps& get_steps, ISetSteps& set_steps);
    void merge_nodes(expression& e, const std::vector<dag_usage>& usages, node_id to,
                     const std::vector<std::pair<evaluation*, record*>>& evaluations);
private:
    IRedirectUsages& redirect_usages_;
    IWarmNeighbourhood& warm_neighbourhood_;
    IUnindexColumns& unindex_columns_;
    IDropRecords& drop_records_;
    ICountSteps& count_steps_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
};

#define DAG_NODE_MERGER_TEMPLATE                                                                                     \
    template<typename IRedirectUsages, typename IWarmNeighbourhood, typename IUnindexColumns, typename IDropRecords,  \
             typename ICountSteps, typename IGetSteps, typename ISetSteps>
#define DAG_NODE_MERGER                                                                                              \
    dag_node_merger<IRedirectUsages, IWarmNeighbourhood, IUnindexColumns, IDropRecords, ICountSteps, IGetSteps,      \
                    ISetSteps>

DAG_NODE_MERGER_TEMPLATE
DAG_NODE_MERGER::dag_node_merger(IRedirectUsages& redirect_usages, IWarmNeighbourhood& warm_neighbourhood,
                                 IUnindexColumns& unindex_columns, IDropRecords& drop_records,
                                 ICountSteps& count_steps, IGetSteps& get_steps, ISetSteps& set_steps)
    : redirect_usages_(redirect_usages)
    , warm_neighbourhood_(warm_neighbourhood)
    , unindex_columns_(unindex_columns)
    , drop_records_(drop_records)
    , count_steps_(count_steps)
    , get_steps_(get_steps)
    , set_steps_(set_steps) {}

DAG_NODE_MERGER_TEMPLATE
void DAG_NODE_MERGER::merge_nodes(expression& e, const std::vector<dag_usage>& usages, node_id to,
                                  const std::vector<std::pair<evaluation*, record*>>& evaluations) {
    const std::vector<node_id> freed = redirect_usages_.redirect_usages(e, usages, to);
    warm_neighbourhood_.warm_neighbourhood(e, to);
    unindex_columns_.unindex_columns(e, freed);
    for (const auto& [merged_in, root] : evaluations) {
        size_t going = 0;
        for (const record& gone : drop_records_.drop_records(*merged_in, freed))
            going += count_steps_.count_steps(gone);
        set_steps_.set_steps(*root, get_steps_.get_steps(*root) - going);
    }
}

#undef DAG_NODE_MERGER_TEMPLATE
#undef DAG_NODE_MERGER

#endif
