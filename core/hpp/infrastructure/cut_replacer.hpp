#ifndef CUT_REPLACER_HPP
#define CUT_REPLACER_HPP

#include <utility>
#include "value_objects/cut_call.hpp"
#include "value_objects/replacement.hpp"

// Writes a replacement, with no evaluation: the cut's syntax becomes one call to the candidate, and in every row the
// cut's records become that call's record. Rows are written in the replacement's order, so a row made inside another
// row's call finds that call's record already in place.
template<typename IReplaceSyntax, typename IReplaceRecords>
struct cut_replacer {
    cut_replacer(IReplaceSyntax& replace_syntax, IReplaceRecords& replace_records);
    cut_call replace_cut(replacement written);
private:
    IReplaceSyntax& replace_syntax_;
    IReplaceRecords& replace_records_;
};

#define CUT_REPLACER_TEMPLATE template<typename IReplaceSyntax, typename IReplaceRecords>
#define CUT_REPLACER cut_replacer<IReplaceSyntax, IReplaceRecords>

CUT_REPLACER_TEMPLATE
CUT_REPLACER::cut_replacer(IReplaceSyntax& replace_syntax, IReplaceRecords& replace_records)
    : replace_syntax_(replace_syntax)
    , replace_records_(replace_records) {}

CUT_REPLACER_TEMPLATE
cut_call CUT_REPLACER::replace_cut(replacement written) {
    const cut_call call = replace_syntax_.replace_syntax(written.cut, written.region, written.candidate);
    for (replacement_row& row : written.rows)
        replace_records_.replace_records(*row.evaluation, written.region, call, std::move(row.call));
    return call;
}

#undef CUT_REPLACER_TEMPLATE
#undef CUT_REPLACER

#endif
