#ifndef DAG_CALL_INLINER_HPP
#define DAG_CALL_INLINER_HPP

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/dag_input.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_written_body.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Inlines a call of a helper in shared syntax, with no evaluation: a law, the mirror image of extracting a cut, so it
// holds on every input and needs no check. The helper's body is written into the caller as new nodes, each param
// standing for the call's child in its slot, so a param read twice is two edges into one node, shared; every usage of
// the call is pointed at what the body's root became, and whatever is left unused is freed (the call, and the helper
// if that was its last call). In every evaluation of the caller, the nodes the body created take
// their records from the call's evaluation of the helper, and the freed nodes' records go, the call's with what is
// left of that evaluation. Each trace record then takes the steps of the records come, less those gone: they are
// counted, never the whole trace. The freed nodes' keys go and the created nodes are keyed; what is written, and the
// nodes above it, are warmed. Returns false, changing nothing, when the callee is a primitive.
template<typename IWriteBody, typename IGetUsages, typename IRedirectUsages, typename IWarmNeighbourhood,
         typename IListEvaluations, typename IReplaceRecords, typename ICountSteps, typename IGetSteps,
         typename ISetSteps, typename IUnindexColumns, typename IIndexColumns>
struct dag_call_inliner {
    dag_call_inliner(IWriteBody& write_body, IGetUsages& get_usages, IRedirectUsages& redirect_usages,
                     IWarmNeighbourhood& warm_neighbourhood, IListEvaluations& list_evaluations,
                     IReplaceRecords& replace_records, ICountSteps& count_steps, IGetSteps& get_steps,
                     ISetSteps& set_steps, IUnindexColumns& unindex_columns, IIndexColumns& index_columns);
    bool try_inline_call(expression& caller, node_id call_node);
private:
    IWriteBody& write_body_;
    IGetUsages& get_usages_;
    IRedirectUsages& redirect_usages_;
    IWarmNeighbourhood& warm_neighbourhood_;
    IListEvaluations& list_evaluations_;
    IReplaceRecords& replace_records_;
    ICountSteps& count_steps_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
    IUnindexColumns& unindex_columns_;
    IIndexColumns& index_columns_;
};

#define DAG_CALL_INLINER_TEMPLATE                                                                                    \
    template<typename IWriteBody, typename IGetUsages, typename IRedirectUsages, typename IWarmNeighbourhood,        \
             typename IListEvaluations, typename IReplaceRecords, typename ICountSteps, typename IGetSteps,           \
             typename ISetSteps, typename IUnindexColumns, typename IIndexColumns>
#define DAG_CALL_INLINER                                                                                             \
    dag_call_inliner<IWriteBody, IGetUsages, IRedirectUsages, IWarmNeighbourhood, IListEvaluations,                 \
                     IReplaceRecords, ICountSteps, IGetSteps, ISetSteps, IUnindexColumns, IIndexColumns>

DAG_CALL_INLINER_TEMPLATE
DAG_CALL_INLINER::dag_call_inliner(IWriteBody& write_body, IGetUsages& get_usages, IRedirectUsages& redirect_usages,
                                   IWarmNeighbourhood& warm_neighbourhood, IListEvaluations& list_evaluations,
                                   IReplaceRecords& replace_records, ICountSteps& count_steps, IGetSteps& get_steps,
                                   ISetSteps& set_steps, IUnindexColumns& unindex_columns,
                                   IIndexColumns& index_columns)
    : write_body_(write_body)
    , get_usages_(get_usages)
    , redirect_usages_(redirect_usages)
    , warm_neighbourhood_(warm_neighbourhood)
    , list_evaluations_(list_evaluations)
    , replace_records_(replace_records)
    , count_steps_(count_steps)
    , get_steps_(get_steps)
    , set_steps_(set_steps)
    , unindex_columns_(unindex_columns)
    , index_columns_(index_columns) {}

// The call's records are read before any syntax changes, so the evaluations listed are those the call was made in; the
// call's own record leaves its evaluation first, as the call whose body the created nodes take their records from.
DAG_CALL_INLINER_TEMPLATE
bool DAG_CALL_INLINER::try_inline_call(expression& caller, node_id call_node) {
    const node::call call = std::get<node::call>(caller.nodes.at(call_node).content);
    const expression* const callee = call.definition->expression.get();
    if (callee == nullptr) return false;
    const std::vector<std::pair<evaluation*, record*>> evaluations = list_evaluations_.list_evaluations(&caller);
    std::vector<dag_input> arguments;
    arguments.reserve(call.children.size());
    for (const node_id child : call.children)
        arguments.push_back(dag_input{.source = child});
    const dag_written_body written_body = write_body_.write_body(*callee, caller, arguments);
    const std::set<dag_usage>& usages = get_usages_.get_usages(call_node);
    std::vector<node_id> freed = redirect_usages_.redirect_usages(
        caller, std::vector<dag_usage>(usages.begin(), usages.end()), written_body.root);
    warm_neighbourhood_.warm_neighbourhood(caller, written_body.root);
    unindex_columns_.unindex_columns(caller, freed);
    const auto call_freed = std::find(freed.begin(), freed.end(), call_node);
    DEBUG_ASSERT(call_freed != freed.end());
    freed.erase(call_freed);
    std::vector<evaluation*> inlined_into;
    for (const auto& [evaluated, root] : evaluations) {
        inlined_into.push_back(evaluated);
        evaluated->owners.erase(call_node);
        record call_record = std::move(evaluated->records.extract(call_node).mapped());
        size_t going = count_steps_.count_steps(call_record);
        size_t coming = 0;
        const evaluation& body = *call_record.evaluations.front();
        for (const auto& [body_node, made] : written_body.created)
            coming += count_steps_.count_steps(body.records.at(body_node));
        for (const record& gone :
             replace_records_.replace_records(*evaluated, freed, written_body.created, std::move(call_record)))
            going += count_steps_.count_steps(gone);
        set_steps_.set_steps(*root, get_steps_.get_steps(*root) + coming - going);
    }
    std::vector<node_id> created;
    for (const auto& [body_node, made] : written_body.created)
        created.push_back(made);
    index_columns_.index_columns(caller, created, inlined_into);
    return true;
}

#undef DAG_CALL_INLINER_TEMPLATE
#undef DAG_CALL_INLINER

#endif
