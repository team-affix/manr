#ifndef DAG_REWRITE_LISTER_HPP
#define DAG_REWRITE_LISTER_HPP

#include <optional>
#include <vector>
#include "value_objects/dag_rewrite.hpp"
#include "value_objects/dag_rewrites.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/law.hpp"
#include "value_objects/law_book.hpp"
#include "value_objects/node_id.hpp"

// Lists the rewrites of every law of its book that can be written at one node of shared syntax, in the book's order,
// writing nothing.
template<typename IRewriteLaw>
struct dag_rewrite_lister {
    dag_rewrite_lister(IRewriteLaw& rewrite_law, law_book laws);
    dag_rewrites list_rewrites(expression& e, node_id id);
private:
    IRewriteLaw& rewrite_law_;
    law_book laws_;
};

#define DAG_REWRITE_LISTER_TEMPLATE template<typename IRewriteLaw>
#define DAG_REWRITE_LISTER dag_rewrite_lister<IRewriteLaw>

DAG_REWRITE_LISTER_TEMPLATE
DAG_REWRITE_LISTER::dag_rewrite_lister(IRewriteLaw& rewrite_law, law_book laws)
    : rewrite_law_(rewrite_law)
    , laws_(std::move(laws)) {}

DAG_REWRITE_LISTER_TEMPLATE
dag_rewrites DAG_REWRITE_LISTER::list_rewrites(expression& e, node_id id) {
    dag_rewrites listed{.nongrowing = {}, .growing = {}};
    for (const law& applied : laws_.nongrowing) {
        std::optional<dag_rewrite> rewritten = rewrite_law_.rewrite_law(e, id, applied);
        if (!rewritten.has_value()) continue;
        listed.nongrowing.push_back(std::move(rewritten.value()));
    }
    for (const law& applied : laws_.growing) {
        std::optional<dag_rewrite> rewritten = rewrite_law_.rewrite_law(e, id, applied);
        if (!rewritten.has_value()) continue;
        listed.growing.push_back(std::move(rewritten.value()));
    }
    return listed;
}

#undef DAG_REWRITE_LISTER_TEMPLATE
#undef DAG_REWRITE_LISTER

#endif
