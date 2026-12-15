#ifndef LAW_APPLIER_HPP
#define LAW_APPLIER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/law.hpp"
#include "value_objects/law_match.hpp"
#include "value_objects/traced_cut.hpp"

// How many places the law applier may try before giving up, unless the caller says otherwise.
inline constexpr size_t k_core_default_max_law_tries = 256;

// Applies a law at one of the places it matches in the model or its helpers, chosen at random, every place as
// likely: a node of what the model reaches is drawn, every one as likely, until the law matches there or the tries run
// out. Never listing the matches keeps a move's cost apart from the model's size. A place whose rewrite could not be
// inlined (an argument read twice would be computed twice) is no match. The rewrite is written in place of the cut the
// pattern covers, if it agrees with the cut on every input the cut sees (the one rule). Returns whether the model
// changed.
template<typename IGetNodeCount, typename IGetNode, typename IMatchLaw, typename IReadCut, typename IWriteTerms,
         typename IMakeDefinition, typename IMakeName, typename IFindGain, typename ITryWriteCandidate,
         typename IDraw>
struct law_applier {
    law_applier(IGetNodeCount& get_node_count, IGetNode& get_node, IMatchLaw& match_law, IReadCut& read_cut,
                IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                IFindGain& find_gain, ITryWriteCandidate& try_write_candidate, IDraw& draw,
                size_t max_tries = k_core_default_max_law_tries);
    bool try_apply_law(expression& model, const law& applied);
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IMatchLaw& match_law_;
    IReadCut& read_cut_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    IFindGain& find_gain_;
    ITryWriteCandidate& try_write_candidate_;
    IDraw& draw_;
    size_t max_tries_;
};

#define LAW_APPLIER_TEMPLATE                                                                                       \
    template<typename IGetNodeCount, typename IGetNode, typename IMatchLaw, typename IReadCut, typename IWriteTerms, \
             typename IMakeDefinition, typename IMakeName, typename IFindGain, typename ITryWriteCandidate,       \
             typename IDraw>
#define LAW_APPLIER                                                                                                \
    law_applier<IGetNodeCount, IGetNode, IMatchLaw, IReadCut, IWriteTerms, IMakeDefinition, IMakeName, IFindGain, \
                ITryWriteCandidate, IDraw>

LAW_APPLIER_TEMPLATE
LAW_APPLIER::law_applier(IGetNodeCount& get_node_count, IGetNode& get_node, IMatchLaw& match_law,
                         IReadCut& read_cut, IWriteTerms& write_terms, IMakeDefinition& make_definition,
                         IMakeName& make_name, IFindGain& find_gain, ITryWriteCandidate& try_write_candidate,
                         IDraw& draw, size_t max_tries)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , match_law_(match_law)
    , read_cut_(read_cut)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , find_gain_(find_gain)
    , try_write_candidate_(try_write_candidate)
    , draw_(draw)
    , max_tries_(max_tries) {}

LAW_APPLIER_TEMPLATE
bool LAW_APPLIER::try_apply_law(expression&, const law& applied) {
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return false;
    for (size_t tried = 0; tried < max_tries_; ++tried) {
        const auto [searched, id] = get_node_.get_node(draw_.draw(node_count));
        const std::optional<law_match> matched = match_law_.match_law(*searched, id, applied);
        if (!matched.has_value()) continue;
        const traced_cut traced = read_cut_.read_cut(matched.value().cut);
        const term& rewrite = matched.value().rewrite;
        std::shared_ptr<const function_definition> rewritten = make_definition_.make_definition(
            make_name_.make_name(), write_terms_.write_terms(traced.signature.parameter_count, {rewrite}));
        const bool inlinable = find_gain_.find_gain(traced, *rewritten).has_value();
        if (!inlinable) continue;
        return try_write_candidate_.try_write_candidate(traced, std::move(rewritten));
    }
    return false;
}

#undef LAW_APPLIER_TEMPLATE
#undef LAW_APPLIER

#endif
