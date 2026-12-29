#ifndef DAG_LAW_REWRITER_HPP
#define DAG_LAW_REWRITER_HPP

#include <memory>
#include <optional>
#include <set>
#include <vector>
#include "value_objects/dag_rewrite.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/law.hpp"
#include "value_objects/law_match.hpp"
#include "value_objects/traced_cut.hpp"
#include "debug_assert.hpp"

// Rewrites a law at one node of shared syntax, writing nothing: the law's pattern is matched there, the cut it covers
// is read, and the rewrite is made a definition over the cut's inputs, to take every usage of the node, since a law
// holds on every input. Nothing when the pattern does not match there or the rewrite cannot be written in the cut's
// place (it has no gain).
template<typename IMatchLaw, typename IReadCut, typename IWriteTerms, typename IMakeDefinition, typename IMakeName,
         typename IGetUsages, typename IFindGain>
struct dag_law_rewriter {
    dag_law_rewriter(IMatchLaw& match_law, IReadCut& read_cut, IWriteTerms& write_terms,
                     IMakeDefinition& make_definition, IMakeName& make_name, IGetUsages& get_usages,
                     IFindGain& find_gain);
    std::optional<dag_rewrite> rewrite_law(expression& e, node_id id, const law& applied);
private:
    IMatchLaw& match_law_;
    IReadCut& read_cut_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    IGetUsages& get_usages_;
    IFindGain& find_gain_;
};

#define DAG_LAW_REWRITER_TEMPLATE                                                                                    \
    template<typename IMatchLaw, typename IReadCut, typename IWriteTerms, typename IMakeDefinition,                  \
             typename IMakeName, typename IGetUsages, typename IFindGain>
#define DAG_LAW_REWRITER                                                                                             \
    dag_law_rewriter<IMatchLaw, IReadCut, IWriteTerms, IMakeDefinition, IMakeName, IGetUsages, IFindGain>

DAG_LAW_REWRITER_TEMPLATE
DAG_LAW_REWRITER::dag_law_rewriter(IMatchLaw& match_law, IReadCut& read_cut, IWriteTerms& write_terms,
                                   IMakeDefinition& make_definition, IMakeName& make_name, IGetUsages& get_usages,
                                   IFindGain& find_gain)
    : match_law_(match_law)
    , read_cut_(read_cut)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , get_usages_(get_usages)
    , find_gain_(find_gain) {}

DAG_LAW_REWRITER_TEMPLATE
std::optional<dag_rewrite> DAG_LAW_REWRITER::rewrite_law(expression& e, node_id id, const law& applied) {
    const std::optional<law_match> matched = match_law_.match_law(e, id, applied);
    if (!matched.has_value()) return std::nullopt;
    traced_cut traced = read_cut_.read_cut(matched.value().cut);
    DEBUG_ASSERT(traced.region.edges == matched.value().cut.frontier);
    std::shared_ptr<const function_definition> rewritten = make_definition_.make_definition(
        make_name_.make_name(), write_terms_.write_terms(traced.signature.parameter_count, {matched.value().rewrite}));
    const std::set<dag_usage>& all = get_usages_.get_usages(id);
    std::vector<dag_usage> usages(all.begin(), all.end());
    const bool writable = find_gain_.find_gain(traced, usages, *rewritten).has_value();
    if (!writable) return std::nullopt;
    return dag_rewrite{.traced = std::move(traced), .usages = std::move(usages), .definition = std::move(rewritten)};
}

#undef DAG_LAW_REWRITER_TEMPLATE
#undef DAG_LAW_REWRITER

#endif
