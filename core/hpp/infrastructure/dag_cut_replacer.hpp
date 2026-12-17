#ifndef DAG_CUT_REPLACER_HPP
#define DAG_CUT_REPLACER_HPP

#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/dag_interned_body.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/node.hpp"
#include "value_objects/replacement.hpp"
#include "debug_assert.hpp"

// Writes a replacement in shared syntax, with no evaluation: the candidate's body is interned into the cut's
// expression, each param standing for the cut's input at its index, the chosen usages of the cut's root are pointed at
// what its root became, and whatever is left unused is freed. In every row the freed nodes' records go and the created
// nodes take their records from the candidate's call there; each row's trace record then takes the steps of the
// records come, less those gone: they are counted, never the whole trace. What is written, and the nodes above it,
// are warmed.
template<typename IReadInputs, typename IInternBody, typename IRedirectUsages, typename IWarmNeighbourhood,
         typename IReplaceRecords, typename ICountSteps, typename IGetSteps, typename ISetSteps>
struct dag_cut_replacer {
    dag_cut_replacer(IReadInputs& read_inputs, IInternBody& intern_body, IRedirectUsages& redirect_usages,
                     IWarmNeighbourhood& warm_neighbourhood, IReplaceRecords& replace_records,
                     ICountSteps& count_steps, IGetSteps& get_steps, ISetSteps& set_steps);
    void replace_cut(replacement written, const std::vector<dag_usage>& usages);
private:
    IReadInputs& read_inputs_;
    IInternBody& intern_body_;
    IRedirectUsages& redirect_usages_;
    IWarmNeighbourhood& warm_neighbourhood_;
    IReplaceRecords& replace_records_;
    ICountSteps& count_steps_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
};

#define DAG_CUT_REPLACER_TEMPLATE                                                                                    \
    template<typename IReadInputs, typename IInternBody, typename IRedirectUsages, typename IWarmNeighbourhood,      \
             typename IReplaceRecords, typename ICountSteps, typename IGetSteps, typename ISetSteps>
#define DAG_CUT_REPLACER                                                                                             \
    dag_cut_replacer<IReadInputs, IInternBody, IRedirectUsages, IWarmNeighbourhood, IReplaceRecords, ICountSteps,    \
                     IGetSteps, ISetSteps>

DAG_CUT_REPLACER_TEMPLATE
DAG_CUT_REPLACER::dag_cut_replacer(IReadInputs& read_inputs, IInternBody& intern_body,
                                   IRedirectUsages& redirect_usages, IWarmNeighbourhood& warm_neighbourhood,
                                   IReplaceRecords& replace_records, ICountSteps& count_steps, IGetSteps& get_steps,
                                   ISetSteps& set_steps)
    : read_inputs_(read_inputs)
    , intern_body_(intern_body)
    , redirect_usages_(redirect_usages)
    , warm_neighbourhood_(warm_neighbourhood)
    , replace_records_(replace_records)
    , count_steps_(count_steps)
    , get_steps_(get_steps)
    , set_steps_(set_steps) {}

DAG_CUT_REPLACER_TEMPLATE
void DAG_CUT_REPLACER::replace_cut(replacement written, const std::vector<dag_usage>& usages) {
    expression& e = *written.cut.expression;
    const dag_interned_body interned =
        intern_body_.intern_body(*written.candidate->expression, e, read_inputs_.read_inputs(e, written.region));
    DEBUG_ASSERT(interned.root != written.cut.root);
    const std::vector<node_id> freed = redirect_usages_.redirect_usages(e, usages, interned.root);
    warm_neighbourhood_.warm_neighbourhood(e, interned.root);
    for (replacement_row& row : written.rows) {
        size_t coming = 0;
        const evaluation& body = *row.call.evaluations.front();
        for (const auto& [body_node, made] : interned.created)
            coming += count_steps_.count_steps(body.records.at(body_node));
        const std::vector<record> taken =
            replace_records_.replace_records(*row.evaluation, freed, interned.created, std::move(row.call));
        size_t going = 0;
        for (const record& gone : taken)
            going += count_steps_.count_steps(gone);
        set_steps_.set_steps(*row.trace_record, get_steps_.get_steps(*row.trace_record) + coming - going);
    }
}

#undef DAG_CUT_REPLACER_TEMPLATE
#undef DAG_CUT_REPLACER

#endif
