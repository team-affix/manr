#ifndef EXTRACTION_PERTURBER_HPP
#define EXTRACTION_PERTURBER_HPP

#include <optional>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"

// Extracts a random cut of the model into a new helper: one call node, and a param for each of the cut's inputs. The
// helper then joins the vocabulary, so later steps can call it in other places, which is how a helper comes to pay
// for itself. Returns whether it changed the model.
template<typename IMakeCut, typename ITryExtractCut, typename IMakeName>
struct extraction_perturber {
    extraction_perturber(IMakeCut& make_cut, ITryExtractCut& try_extract_cut, IMakeName& make_name);
    bool perturb_extraction(expression& model);
private:
    IMakeCut& make_cut_;
    ITryExtractCut& try_extract_cut_;
    IMakeName& make_name_;
};

#define EXTRACTION_PERTURBER_TEMPLATE template<typename IMakeCut, typename ITryExtractCut, typename IMakeName>
#define EXTRACTION_PERTURBER extraction_perturber<IMakeCut, ITryExtractCut, IMakeName>

EXTRACTION_PERTURBER_TEMPLATE
EXTRACTION_PERTURBER::extraction_perturber(IMakeCut& make_cut, ITryExtractCut& try_extract_cut, IMakeName& make_name)
    : make_cut_(make_cut)
    , try_extract_cut_(try_extract_cut)
    , make_name_(make_name) {}

EXTRACTION_PERTURBER_TEMPLATE
bool EXTRACTION_PERTURBER::perturb_extraction(expression& model) {
    const std::optional<cut> made = make_cut_.make_cut(model);
    if (!made.has_value()) return false;
    return try_extract_cut_.try_extract_cut(made.value(), make_name_.make_name()) != nullptr;
}

#undef EXTRACTION_PERTURBER_TEMPLATE
#undef EXTRACTION_PERTURBER

#endif
