#ifndef LAW_APPLIER_HPP
#define LAW_APPLIER_HPP

#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/law.hpp"
#include "value_objects/law_match.hpp"
#include "value_objects/traced_cut.hpp"

// Applies a law at one of the places it matches in the model or its helpers, chosen at random, every place as
// likely: the rewrite is written in place of the cut the pattern covers, if it agrees with the cut on every input the
// cut sees (the one rule). Returns whether the model changed.
template<typename IFindExpressions, typename IMatchLaw, typename IReadCut, typename IWriteTerms,
         typename IMakeDefinition, typename IMakeName, typename ITryWriteCandidate, typename IDraw>
struct law_applier {
    law_applier(IFindExpressions& find_expressions, IMatchLaw& match_law, IReadCut& read_cut,
                IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                ITryWriteCandidate& try_write_candidate, IDraw& draw);
    bool try_apply_law(expression& model, const law& applied);
private:
    IFindExpressions& find_expressions_;
    IMatchLaw& match_law_;
    IReadCut& read_cut_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    ITryWriteCandidate& try_write_candidate_;
    IDraw& draw_;
};

#define LAW_APPLIER_TEMPLATE                                                                                       \
    template<typename IFindExpressions, typename IMatchLaw, typename IReadCut, typename IWriteTerms,              \
             typename IMakeDefinition, typename IMakeName, typename ITryWriteCandidate, typename IDraw>
#define LAW_APPLIER                                                                                                \
    law_applier<IFindExpressions, IMatchLaw, IReadCut, IWriteTerms, IMakeDefinition, IMakeName,                   \
                ITryWriteCandidate, IDraw>

LAW_APPLIER_TEMPLATE
LAW_APPLIER::law_applier(IFindExpressions& find_expressions, IMatchLaw& match_law, IReadCut& read_cut,
                         IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                         ITryWriteCandidate& try_write_candidate, IDraw& draw)
    : find_expressions_(find_expressions)
    , match_law_(match_law)
    , read_cut_(read_cut)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , try_write_candidate_(try_write_candidate)
    , draw_(draw) {}

LAW_APPLIER_TEMPLATE
bool LAW_APPLIER::try_apply_law(expression& model, const law& applied) {
    std::vector<law_match> matches;
    for (expression* const searched : find_expressions_.find_expressions(model, {}))
        for (const auto& [id, found] : searched->nodes) {
            std::optional<law_match> matched = match_law_.match_law(*searched, id, applied);
            if (!matched.has_value()) continue;
            matches.push_back(std::move(matched.value()));
        }
    if (matches.empty()) return false;
    law_match& chosen = matches[draw_.draw(matches.size())];
    const traced_cut traced = read_cut_.read_cut(chosen.cut);
    std::shared_ptr<const function_definition> rewritten = make_definition_.make_definition(
        make_name_.make_name(), write_terms_.write_terms(traced.signature.parameter_count, {chosen.rewrite}));
    return try_write_candidate_.try_write_candidate(traced, std::move(rewritten), model);
}

#undef LAW_APPLIER_TEMPLATE
#undef LAW_APPLIER

#endif
