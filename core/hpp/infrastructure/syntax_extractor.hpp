#ifndef SYNTAX_EXTRACTOR_HPP
#define SYNTAX_EXTRACTOR_HPP

#include <string>
#include <utility>
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/function_signature.hpp"

// Extracts a cut's syntax into a helper: the cut is copied into a helper, and a call to it replaces the cut.
template<typename ICopyCut, typename IReplaceSyntax>
struct syntax_extractor {
    syntax_extractor(ICopyCut& copy_cut, IReplaceSyntax& replace_syntax);
    extracted_cut extract_syntax(const cut& extracted, const cut_region& region, const function_signature& signature,
                                 std::string name);
private:
    ICopyCut& copy_cut_;
    IReplaceSyntax& replace_syntax_;
};

#define SYNTAX_EXTRACTOR_TEMPLATE template<typename ICopyCut, typename IReplaceSyntax>
#define SYNTAX_EXTRACTOR syntax_extractor<ICopyCut, IReplaceSyntax>

SYNTAX_EXTRACTOR_TEMPLATE
SYNTAX_EXTRACTOR::syntax_extractor(ICopyCut& copy_cut, IReplaceSyntax& replace_syntax)
    : copy_cut_(copy_cut)
    , replace_syntax_(replace_syntax) {}

SYNTAX_EXTRACTOR_TEMPLATE
extracted_cut SYNTAX_EXTRACTOR::extract_syntax(const cut& extracted, const cut_region& region,
                                               const function_signature& signature, std::string name) {
    copied_cut made = copy_cut_.copy_cut(extracted, region, signature, std::move(name));
    const cut_call call = replace_syntax_.replace_syntax(extracted, region, made.helper);
    return extracted_cut{
        .helper = std::move(made.helper), .call = call, .copied = std::move(made.copied),
        .edge_params = std::move(made.edge_params)};
}

#undef SYNTAX_EXTRACTOR_TEMPLATE
#undef SYNTAX_EXTRACTOR

#endif
