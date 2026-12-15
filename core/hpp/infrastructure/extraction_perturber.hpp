#ifndef EXTRACTION_PERTURBER_HPP
#define EXTRACTION_PERTURBER_HPP

#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_signature.hpp"

// Extracts a random cut of the model into a new helper, if the acceptor takes the change in size: one call node, and a
// param for each of the cut's inputs. The helper then joins the vocabulary, so later steps can call it in other
// places, which is how a helper comes to pay for itself. Returns whether it changed the model.
template<typename IFindCuts, typename IFindRegion, typename IFindSignature, typename IAcceptMove,
         typename ITryExtractCut, typename IMakeName, typename IDraw>
struct extraction_perturber {
    extraction_perturber(IFindCuts& find_cuts, IFindRegion& find_region, IFindSignature& find_signature,
                         IAcceptMove& accept_move, ITryExtractCut& try_extract_cut, IMakeName& make_name,
                         IDraw& draw);
    bool perturb_extraction(expression& model);
private:
    IFindCuts& find_cuts_;
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IAcceptMove& accept_move_;
    ITryExtractCut& try_extract_cut_;
    IMakeName& make_name_;
    IDraw& draw_;
};

#define EXTRACTION_PERTURBER_TEMPLATE                                                                              \
    template<typename IFindCuts, typename IFindRegion, typename IFindSignature, typename IAcceptMove,            \
             typename ITryExtractCut, typename IMakeName, typename IDraw>
#define EXTRACTION_PERTURBER                                                                                       \
    extraction_perturber<IFindCuts, IFindRegion, IFindSignature, IAcceptMove, ITryExtractCut, IMakeName, IDraw>

EXTRACTION_PERTURBER_TEMPLATE
EXTRACTION_PERTURBER::extraction_perturber(IFindCuts& find_cuts, IFindRegion& find_region,
                                           IFindSignature& find_signature, IAcceptMove& accept_move,
                                           ITryExtractCut& try_extract_cut, IMakeName& make_name, IDraw& draw)
    : find_cuts_(find_cuts)
    , find_region_(find_region)
    , find_signature_(find_signature)
    , accept_move_(accept_move)
    , try_extract_cut_(try_extract_cut)
    , make_name_(make_name)
    , draw_(draw) {}

EXTRACTION_PERTURBER_TEMPLATE
bool EXTRACTION_PERTURBER::perturb_extraction(expression& model) {
    const std::vector<cut> cuts = find_cuts_.find_cuts(model);
    if (cuts.empty()) return false;
    const cut& chosen = cuts[draw_.draw(cuts.size())];
    const cut_region region = find_region_.find_region(chosen);
    const function_signature signature = find_signature_.find_signature(chosen, region);
    const long long added = 1 + static_cast<long long>(signature.parameter_count);
    if (!accept_move_.accept_move(-added)) return false;
    return try_extract_cut_.try_extract_cut(chosen, make_name_.make_name()) != nullptr;
}

#undef EXTRACTION_PERTURBER_TEMPLATE
#undef EXTRACTION_PERTURBER

#endif
