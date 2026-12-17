#ifndef DAG_COLUMN_INDEXER_HPP
#define DAG_COLUMN_INDEXER_HPP

#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Keys nodes just written in shared syntax by their bits, once their records are in place, the mirror image of the
// column unindexer: each is kept under the hash of its bits in every evaluation of its expression, if that expression
// is the keyed one.
template<typename IGetKeyed, typename IHashColumns, typename IInsertColumn>
struct dag_column_indexer {
    dag_column_indexer(IGetKeyed& get_keyed, IHashColumns& hash_columns, IInsertColumn& insert_column);
    void index_columns(const expression& e, const std::vector<node_id>& ids,
                       const std::vector<evaluation*>& evaluations);
private:
    IGetKeyed& get_keyed_;
    IHashColumns& hash_columns_;
    IInsertColumn& insert_column_;
};

#define DAG_COLUMN_INDEXER_TEMPLATE template<typename IGetKeyed, typename IHashColumns, typename IInsertColumn>
#define DAG_COLUMN_INDEXER dag_column_indexer<IGetKeyed, IHashColumns, IInsertColumn>

DAG_COLUMN_INDEXER_TEMPLATE
DAG_COLUMN_INDEXER::dag_column_indexer(IGetKeyed& get_keyed, IHashColumns& hash_columns,
                                       IInsertColumn& insert_column)
    : get_keyed_(get_keyed)
    , hash_columns_(hash_columns)
    , insert_column_(insert_column) {}

DAG_COLUMN_INDEXER_TEMPLATE
void DAG_COLUMN_INDEXER::index_columns(const expression& e, const std::vector<node_id>& ids,
                                       const std::vector<evaluation*>& evaluations) {
    if (&e != get_keyed_.get_keyed()) return;
    for (const node_id id : ids)
        insert_column_.insert_column(id, hash_columns_.hash_columns(id, evaluations));
}

#undef DAG_COLUMN_INDEXER_TEMPLATE
#undef DAG_COLUMN_INDEXER

#endif
