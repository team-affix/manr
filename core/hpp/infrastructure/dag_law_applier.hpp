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
#include "value_objects/law_match.hpp"
#include "value_objects/traced_cut.hpp"
#include "debug_assert.hpp"

// Applies a law at one of the places it matches in a model of shared syntax or its helpers, chosen at random, every
// place as likely: a node of what the model reaches is chosen, every one as likely, until the law matches there and its
// rewrite can be written, or the tries run out. Never listing the matches keeps a move's cost apart from the model's
// size. The rewrite takes every usage of the matched node, since a law holds on every input, if it agrees with the cut
// the pattern covers on every input the cut sees (the one rule). Returns whether the model changed.
template<typename IGetNodeCount, typename IGetNode, typename IMatchLaw, typename IReadCut, typename IWriteTerms,
         typename IMakeDefinition, typename IMakeName, typename IGetUsages, typename IFindGain,
         typename ITryWriteCandidate, typename IChoose>
struct dag_law_applier {
    dag_law_applier(IGetNodeCount& get_node_count, IGetNode& get_node, IMatchLaw& match_law, IReadCut& read_cut,
                    IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                    IGetUsages& get_usages, IFindGain& find_gain, ITryWriteCandidate& try_write_candidate,
                    IChoose& choose, size_t max_tries = k_core_default_max_law_tries);
    bool try_apply_law(expression& model, const law& applied);
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IMatchLaw& match_law_;
    IReadCut& read_cut_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    IGetUsages& get_usages_;
    IFindGain& find_gain_;
    ITryWriteCandidate& try_write_candidate_;
    IChoose& choose_;
    size_t max_tries_;
};

#define DAG_LAW_APPLIER_TEMPLATE                                                                                     \
    template<typename IGetNodeCount, typename IGetNode, typename IMatchLaw, typename IReadCut, typename IWriteTerms, \
             typename IMakeDefinition, typename IMakeName, typename IGetUsages, typename IFindGain,                  \
             typename ITryWriteCandidate, typename IChoose>
#define DAG_LAW_APPLIER                                                                                              \
    dag_law_applier<IGetNodeCount, IGetNode, IMatchLaw, IReadCut, IWriteTerms, IMakeDefinition, IMakeName,           \
                    IGetUsages, IFindGain, ITryWriteCandidate, IChoose>

DAG_LAW_APPLIER_TEMPLATE
DAG_LAW_APPLIER::dag_law_applier(IGetNodeCount& get_node_count, IGetNode& get_node, IMatchLaw& match_law,
                                 IReadCut& read_cut, IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                 IMakeName& make_name, IGetUsages& get_usages, IFindGain& find_gain,
                                 ITryWriteCandidate& try_write_candidate, IChoose& choose, size_t max_tries)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , match_law_(match_law)
    , read_cut_(read_cut)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , get_usages_(get_usages)
    , find_gain_(find_gain)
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
        const std::optional<law_match> matched = match_law_.match_law(*searched, id, applied);
        if (!matched.has_value()) continue;
        const traced_cut traced = read_cut_.read_cut(matched.value().cut);
        DEBUG_ASSERT(traced.region.edges == matched.value().cut.frontier);
        std::shared_ptr<const function_definition> rewritten = make_definition_.make_definition(
            make_name_.make_name(),
            write_terms_.write_terms(traced.signature.parameter_count, {matched.value().rewrite}));
        const std::set<dag_usage>& all = get_usages_.get_usages(id);
        const std::vector<dag_usage> usages(all.begin(), all.end());
        const bool writable = find_gain_.find_gain(traced, usages, *rewritten).has_value();
        if (!writable) continue;
        return try_write_candidate_.try_write_candidate(traced, usages, std::move(rewritten));
    }
    return false;
}

#undef DAG_LAW_APPLIER_TEMPLATE
#undef DAG_LAW_APPLIER

#endif
