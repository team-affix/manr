#ifndef EXTRACTION_PERTURBER_HPP
#define EXTRACTION_PERTURBER_HPP

#include <optional>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_signature.hpp"

// Extracts a random cut of the model into a new helper, if the acceptor takes the change in size: one call node, and a
// param for each of the cut's inputs. The helper then joins the vocabulary, so later steps can call it in other
// places, which is how a helper comes to pay for itself. Returns whether it changed the model.
template<typename IMakeCut, typename IFindRegion, typename IFindSignature, typename IAcceptMove,
         typename ITryExtractCut, typename IMakeName>
struct extraction_perturber {
    extraction_perturber(IMakeCut& make_cut, IFindRegion& find_region, IFindSignature& find_signature,
                         IAcceptMove& accept_move, ITryExtractCut& try_extract_cut, IMakeName& make_name);
    bool perturb_extraction(expression& model);
private:
    IMakeCut& make_cut_;
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IAcceptMove& accept_move_;
    ITryExtractCut& try_extract_cut_;
    IMakeName& make_name_;
};

#define EXTRACTION_PERTURBER_TEMPLATE                                                                              \
    template<typename IMakeCut, typename IFindRegion, typename IFindSignature, typename IAcceptMove,            \
             typename ITryExtractCut, typename IMakeName>
#define EXTRACTION_PERTURBER                                                                                       \
    extraction_perturber<IMakeCut, IFindRegion, IFindSignature, IAcceptMove, ITryExtractCut, IMakeName>

EXTRACTION_PERTURBER_TEMPLATE
EXTRACTION_PERTURBER::extraction_perturber(IMakeCut& make_cut, IFindRegion& find_region,
                                           IFindSignature& find_signature, IAcceptMove& accept_move,
                                           ITryExtractCut& try_extract_cut, IMakeName& make_name)
    : make_cut_(make_cut)
    , find_region_(find_region)
    , find_signature_(find_signature)
    , accept_move_(accept_move)
    , try_extract_cut_(try_extract_cut)
    , make_name_(make_name) {}

EXTRACTION_PERTURBER_TEMPLATE
bool EXTRACTION_PERTURBER::perturb_extraction(expression& model) {
    const std::optional<cut> made = make_cut_.make_cut(model);
    if (!made.has_value()) return false;
    const cut& chosen = made.value();
    const cut_region region = find_region_.find_region(chosen);
    const function_signature signature = find_signature_.find_signature(chosen, region);
    const long long added = 1 + static_cast<long long>(signature.parameter_count);
    if (!accept_move_.accept_move(-added)) return false;
    return try_extract_cut_.try_extract_cut(chosen, make_name_.make_name()) != nullptr;
}

#undef EXTRACTION_PERTURBER_TEMPLATE
#undef EXTRACTION_PERTURBER

#endif
