#ifndef CUT_SIGNATURE_FINDER_HPP
#define CUT_SIGNATURE_FINDER_HPP

#include "infrastructure/body.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node_id.hpp"

// Finds the type of a function that could stand in for a cut: it takes the cut's inputs (the edges, then the body's
// arguments if the cut reads them) and returns what the cut's root gives.
template<typename IFindType>
struct cut_signature_finder {
    cut_signature_finder(IFindType& find_type);
    function_signature find_signature(const cut& searched, const cut_region& region) const;
private:
    IFindType& find_type_;
};

#define CUT_SIGNATURE_FINDER_TEMPLATE template<typename IFindType>
#define CUT_SIGNATURE_FINDER cut_signature_finder<IFindType>

CUT_SIGNATURE_FINDER_TEMPLATE
CUT_SIGNATURE_FINDER::cut_signature_finder(IFindType& find_type)
    : find_type_(find_type) {}

CUT_SIGNATURE_FINDER_TEMPLATE
function_signature CUT_SIGNATURE_FINDER::find_signature(const cut& searched, const cut_region& region) const {
    const body& syntax = *searched.body;
    function_signature signature{.parameter_types = {}, .return_type = find_type_.find_type(syntax, searched.root)};
    for (const node_id edge : region.edges)
        signature.parameter_types.push_back(find_type_.find_type(syntax, edge));
    if (!region.reads_arguments) return signature;
    for (const type* parameter_type : syntax.get_parameter_types())
        signature.parameter_types.push_back(parameter_type);
    return signature;
}

#undef CUT_SIGNATURE_FINDER_TEMPLATE
#undef CUT_SIGNATURE_FINDER

#endif
