#ifndef DAG_LAW_APPLIER_HPP
#define DAG_LAW_APPLIER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include "infrastructure/law_applier.hpp"
#include "value_objects/choice_options.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/law.hpp"
#include "value_objects/dag_rewrite.hpp"
#include "debug_assert.hpp"

// Applies a law at one of the places it matches in a model of shared syntax or its helpers, chosen at random, every
// place as likely: a node of what the model reaches is chosen, every one as likely, until the law matches there and its
// rewrite can be written, or the tries run out. Never listing the matches keeps a move's cost apart from the model's
// size. The rewrite takes every usage of the matched node, since a law holds on every input, if it agrees with the cut
// the pattern covers on every input the cut sees (the one rule). Returns whether the model changed.
template<typename IGetNodeCount, typename IGetNode, typename IRewriteLaw, typename ITryWriteCandidate,
         typename IChoose>
struct dag_law_applier {
    dag_law_applier(IGetNodeCount& get_node_count, IGetNode& get_node, IRewriteLaw& rewrite_law,
                    ITryWriteCandidate& try_write_candidate, IChoose& choose,
                    size_t max_tries = k_core_default_max_law_tries);
    bool try_apply_law(expression& model, const law& applied);
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IRewriteLaw& rewrite_law_;
    ITryWriteCandidate& try_write_candidate_;
    IChoose& choose_;
    size_t max_tries_;
};

#define DAG_LAW_APPLIER_TEMPLATE                                                                                     \
    template<typename IGetNodeCount, typename IGetNode, typename IRewriteLaw, typename ITryWriteCandidate,          \
             typename IChoose>
#define DAG_LAW_APPLIER dag_law_applier<IGetNodeCount, IGetNode, IRewriteLaw, ITryWriteCandidate, IChoose>

DAG_LAW_APPLIER_TEMPLATE
DAG_LAW_APPLIER::dag_law_applier(IGetNodeCount& get_node_count, IGetNode& get_node, IRewriteLaw& rewrite_law,
                                 ITryWriteCandidate& try_write_candidate, IChoose& choose, size_t max_tries)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , rewrite_law_(rewrite_law)
    , try_write_candidate_(try_write_candidate)
    , choose_(choose)
    , max_tries_(max_tries) {}

DAG_LAW_APPLIER_TEMPLATE
bool DAG_LAW_APPLIER::try_apply_law(expression&, const law& applied) {
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return false;
    for (size_t tried = 0; tried < max_tries_; ++tried) {
        const size_t chosen = choose_.choose(choice_options{.count = node_count, .weights = {}});
        const auto [searched, id] = get_node_.get_node(chosen);
        std::optional<dag_rewrite> rewritten = rewrite_law_.rewrite_law(*searched, id, applied);
        if (!rewritten.has_value()) continue;
        return try_write_candidate_.try_write_candidate(rewritten.value().traced, rewritten.value().usages,
                                                        std::move(rewritten.value().definition));
    }
    return false;
}

#undef DAG_LAW_APPLIER_TEMPLATE
#undef DAG_LAW_APPLIER

#endif
