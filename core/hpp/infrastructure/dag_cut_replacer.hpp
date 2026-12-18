#ifndef DAG_CUT_REPLACER_HPP
#define DAG_CUT_REPLACER_HPP

#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/dag_input.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_written_body.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/node.hpp"
#include "value_objects/replacement.hpp"
#include "debug_assert.hpp"

// Writes a replacement in shared syntax, with no evaluation: the candidate's body is written into the cut's expression
// as new nodes, each param standing for the cut's input at its index, every usage of the cut's root is pointed at what
// its root became, and whatever is left unused is freed: a node of the cut that a parent outside it uses stays. In
// every row the freed nodes' records go and the created nodes take their records from the candidate's call there; each
// row's trace record then takes the steps of the records come, less those gone: they are counted, never the whole
// trace. The freed nodes' keys go, and the created nodes are keyed by their bits once their records are in place.
// What is written, and the nodes above it, are warmed.
template<typename IReadInputs, typename IWriteBody, typename IRedirectUsages, typename IWarmNeighbourhood,
         typename IReplaceRecords, typename ICountSteps, typename IGetSteps, typename ISetSteps,
         typename IUnindexColumns, typename IIndexColumns>
struct dag_cut_replacer {
    dag_cut_replacer(IReadInputs& read_inputs, IWriteBody& write_body, IRedirectUsages& redirect_usages,
                     IWarmNeighbourhood& warm_neighbourhood, IReplaceRecords& replace_records,
                     ICountSteps& count_steps, IGetSteps& get_steps, ISetSteps& set_steps,
                     IUnindexColumns& unindex_columns, IIndexColumns& index_columns);
    void replace_cut(replacement written, const std::vector<dag_usage>& usages);
private:
    IReadInputs& read_inputs_;
    IWriteBody& write_body_;
    IRedirectUsages& redirect_usages_;
    IWarmNeighbourhood& warm_neighbourhood_;
    IReplaceRecords& replace_records_;
    ICountSteps& count_steps_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
    IUnindexColumns& unindex_columns_;
    IIndexColumns& index_columns_;
};

#define DAG_CUT_REPLACER_TEMPLATE                                                                                    \
    template<typename IReadInputs, typename IWriteBody, typename IRedirectUsages, typename IWarmNeighbourhood,      \
             typename IReplaceRecords, typename ICountSteps, typename IGetSteps, typename ISetSteps,                 \
             typename IUnindexColumns, typename IIndexColumns>
#define DAG_CUT_REPLACER                                                                                             \
    dag_cut_replacer<IReadInputs, IWriteBody, IRedirectUsages, IWarmNeighbourhood, IReplaceRecords, ICountSteps,    \
                     IGetSteps, ISetSteps, IUnindexColumns, IIndexColumns>

DAG_CUT_REPLACER_TEMPLATE
DAG_CUT_REPLACER::dag_cut_replacer(IReadInputs& read_inputs, IWriteBody& write_body,
                                   IRedirectUsages& redirect_usages, IWarmNeighbourhood& warm_neighbourhood,
                                   IReplaceRecords& replace_records, ICountSteps& count_steps, IGetSteps& get_steps,
                                   ISetSteps& set_steps, IUnindexColumns& unindex_columns,
                                   IIndexColumns& index_columns)
    : read_inputs_(read_inputs)
    , write_body_(write_body)
    , redirect_usages_(redirect_usages)
    , warm_neighbourhood_(warm_neighbourhood)
    , replace_records_(replace_records)
    , count_steps_(count_steps)
    , get_steps_(get_steps)
    , set_steps_(set_steps)
    , unindex_columns_(unindex_columns)
    , index_columns_(index_columns) {}

DAG_CUT_REPLACER_TEMPLATE
void DAG_CUT_REPLACER::replace_cut(replacement written, const std::vector<dag_usage>& usages) {
    expression& e = *written.cut.expression;
    const dag_written_body written_body =
        write_body_.write_body(*written.candidate->expression, e, read_inputs_.read_inputs(e, written.region));
    DEBUG_ASSERT(written_body.root != written.cut.root);
    const std::vector<node_id> freed = redirect_usages_.redirect_usages(e, usages, written_body.root);
    warm_neighbourhood_.warm_neighbourhood(e, written_body.root);
    unindex_columns_.unindex_columns(e, freed);
    std::vector<evaluation*> evaluations;
    for (replacement_row& row : written.rows) {
        evaluations.push_back(row.evaluation);
        size_t coming = 0;
        const evaluation& body = *row.call.evaluations.front();
        for (const auto& [body_node, made] : written_body.created)
            coming += count_steps_.count_steps(body.records.at(body_node));
        const std::vector<record> taken =
            replace_records_.replace_records(*row.evaluation, freed, written_body.created, std::move(row.call));
        size_t going = 0;
        for (const record& gone : taken)
            going += count_steps_.count_steps(gone);
        set_steps_.set_steps(*row.trace_record, get_steps_.get_steps(*row.trace_record) + coming - going);
    }
    std::vector<node_id> created;
    for (const auto& [body_node, made] : written_body.created)
        created.push_back(made);
    index_columns_.index_columns(e, created, evaluations);
}

#undef DAG_CUT_REPLACER_TEMPLATE
#undef DAG_CUT_REPLACER

#endif
