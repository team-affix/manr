#ifndef CUT_READER_HPP
#define CUT_READER_HPP

#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/traced_cut.hpp"

// Reads a cut off the trace: its region, its signature, and a row for each evaluation of its expression that
// replacing the cut would keep, which is every one not under the cut's own interior.
template<typename IFindRegion, typename IFindSignature, typename IGetRecords, typename IFindEvaluations,
         typename IReadRows>
struct cut_reader {
    cut_reader(IFindRegion& find_region, IFindSignature& find_signature, IGetRecords& get_records,
               IFindEvaluations& find_evaluations, IReadRows& read_rows);
    traced_cut read_cut(const cut& read) const;
private:
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IGetRecords& get_records_;
    IFindEvaluations& find_evaluations_;
    IReadRows& read_rows_;
};

#define CUT_READER_TEMPLATE                                                                              \
    template<typename IFindRegion, typename IFindSignature, typename IGetRecords, typename IFindEvaluations, \
             typename IReadRows>
#define CUT_READER cut_reader<IFindRegion, IFindSignature, IGetRecords, IFindEvaluations, IReadRows>

CUT_READER_TEMPLATE
CUT_READER::cut_reader(IFindRegion& find_region, IFindSignature& find_signature, IGetRecords& get_records,
                       IFindEvaluations& find_evaluations, IReadRows& read_rows)
    : find_region_(find_region)
    , find_signature_(find_signature)
    , get_records_(get_records)
    , find_evaluations_(find_evaluations)
    , read_rows_(read_rows) {}

CUT_READER_TEMPLATE
traced_cut CUT_READER::read_cut(const cut& read) const {
    const cut_region region = find_region_.find_region(read);
    traced_cut traced{
        .cut = read, .region = region, .signature = find_signature_.find_signature(read, region), .rows = {}};
    for (record& root : get_records_.get_records()) {
        const std::vector<cut_row> rows = read_rows_.read_rows(
            read, region, root, find_evaluations_.find_evaluations(root, read.expression, region.interior));
        traced.rows.insert(traced.rows.end(), rows.begin(), rows.end());
    }
    return traced;
}

#undef CUT_READER_TEMPLATE
#undef CUT_READER

#endif
