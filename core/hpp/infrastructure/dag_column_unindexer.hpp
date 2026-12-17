#ifndef DAG_COLUMN_UNINDEXER_HPP
#define DAG_COLUMN_UNINDEXER_HPP

#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Forgets the keys of nodes of shared syntax just freed, the mirror image of the column indexer, if their expression is
// the keyed one.
template<typename IGetKeyed, typename IEraseColumn>
struct dag_column_unindexer {
    dag_column_unindexer(IGetKeyed& get_keyed, IEraseColumn& erase_column);
    void unindex_columns(const expression& e, const std::vector<node_id>& ids);
private:
    IGetKeyed& get_keyed_;
    IEraseColumn& erase_column_;
};

#define DAG_COLUMN_UNINDEXER_TEMPLATE template<typename IGetKeyed, typename IEraseColumn>
#define DAG_COLUMN_UNINDEXER dag_column_unindexer<IGetKeyed, IEraseColumn>

DAG_COLUMN_UNINDEXER_TEMPLATE
DAG_COLUMN_UNINDEXER::dag_column_unindexer(IGetKeyed& get_keyed, IEraseColumn& erase_column)
    : get_keyed_(get_keyed)
    , erase_column_(erase_column) {}

DAG_COLUMN_UNINDEXER_TEMPLATE
void DAG_COLUMN_UNINDEXER::unindex_columns(const expression& e, const std::vector<node_id>& ids) {
    if (&e != get_keyed_.get_keyed()) return;
    for (const node_id id : ids)
        erase_column_.erase_column(id);
}

#undef DAG_COLUMN_UNINDEXER_TEMPLATE
#undef DAG_COLUMN_UNINDEXER

#endif
