#ifndef TERM_PERTURBER_HPP
#define TERM_PERTURBER_HPP

#include <memory>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/term.hpp"
#include "value_objects/traced_cut.hpp"

// Tries a random term in place of a random cut of the model: any term has a chance, so any model is reachable. Returns
// whether the model changed.
template<typename IFindCuts, typename IReadCut, typename IMakeTerm, typename IWriteTerms, typename IMakeDefinition,
         typename ITryWriteCandidate, typename IDraw>
struct term_perturber {
    term_perturber(IFindCuts& find_cuts, IReadCut& read_cut, IMakeTerm& make_term, IWriteTerms& write_terms,
                   IMakeDefinition& make_definition, ITryWriteCandidate& try_write_candidate, IDraw& draw);
    bool perturb_term(expression& model);
private:
    IFindCuts& find_cuts_;
    IReadCut& read_cut_;
    IMakeTerm& make_term_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    ITryWriteCandidate& try_write_candidate_;
    IDraw& draw_;
};

#define TERM_PERTURBER_TEMPLATE                                                                                    \
    template<typename IFindCuts, typename IReadCut, typename IMakeTerm, typename IWriteTerms,                     \
             typename IMakeDefinition, typename ITryWriteCandidate, typename IDraw>
#define TERM_PERTURBER                                                                                             \
    term_perturber<IFindCuts, IReadCut, IMakeTerm, IWriteTerms, IMakeDefinition, ITryWriteCandidate, IDraw>

TERM_PERTURBER_TEMPLATE
TERM_PERTURBER::term_perturber(IFindCuts& find_cuts, IReadCut& read_cut, IMakeTerm& make_term,
                               IWriteTerms& write_terms, IMakeDefinition& make_definition,
                               ITryWriteCandidate& try_write_candidate, IDraw& draw)
    : find_cuts_(find_cuts)
    , read_cut_(read_cut)
    , make_term_(make_term)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , try_write_candidate_(try_write_candidate)
    , draw_(draw) {}

TERM_PERTURBER_TEMPLATE
bool TERM_PERTURBER::perturb_term(expression& model) {
    const std::vector<cut> cuts = find_cuts_.find_cuts(model);
    if (cuts.empty()) return false;
    const traced_cut traced = read_cut_.read_cut(cuts[draw_.draw(cuts.size())]);
    if (traced.rows.empty()) return false;
    const size_t parameter_count = traced.signature.parameter_count;
    std::shared_ptr<const function_definition> candidate = make_definition_.make_definition(
        "term", write_terms_.write_terms(parameter_count, {make_term_.make_term(parameter_count)}));
    return try_write_candidate_.try_write_candidate(traced, std::move(candidate), model);
}

#undef TERM_PERTURBER_TEMPLATE
#undef TERM_PERTURBER

#endif
