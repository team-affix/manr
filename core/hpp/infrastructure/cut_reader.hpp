#ifndef CUT_READER_HPP
#define CUT_READER_HPP

#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_trace.hpp"

// Reads a cut off the trace: its region, its signature, and a row for each accepted invocation of its body that
// replacing the cut would not remove.
template<typename IFindRegion, typename IFindSignature, typename IGetAcceptedInvocations, typename IFindSurvivors,
         typename IReadRows>
struct cut_reader {
    cut_reader(IFindRegion& find_region, IFindSignature& find_signature,
               IGetAcceptedInvocations& get_accepted_invocations, IFindSurvivors& find_survivors,
               IReadRows& read_rows);
    cut_trace read_cut(const cut& read);
private:
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IGetAcceptedInvocations& get_accepted_invocations_;
    IFindSurvivors& find_survivors_;
    IReadRows& read_rows_;
};

#define CUT_READER_TEMPLATE                                                                              \
    template<typename IFindRegion, typename IFindSignature, typename IGetAcceptedInvocations, \
             typename IFindSurvivors, typename IReadRows>
#define CUT_READER cut_reader<IFindRegion, IFindSignature, IGetAcceptedInvocations, IFindSurvivors, IReadRows>

CUT_READER_TEMPLATE
CUT_READER::cut_reader(IFindRegion& find_region, IFindSignature& find_signature,
                       IGetAcceptedInvocations& get_accepted_invocations, IFindSurvivors& find_survivors,
                       IReadRows& read_rows)
    : find_region_(find_region)
    , find_signature_(find_signature)
    , get_accepted_invocations_(get_accepted_invocations)
    , find_survivors_(find_survivors)
    , read_rows_(read_rows) {}

CUT_READER_TEMPLATE
cut_trace CUT_READER::read_cut(const cut& read) {
    const cut_region region = find_region_.find_region(read);
    const std::vector<invocation*> survivors = find_survivors_.find_survivors(
        get_accepted_invocations_.get_accepted_invocations(read.body), region.interior);
    return cut_trace{.traced = read,
                     .region = region,
                     .signature = find_signature_.find_signature(read, region),
                     .rows = read_rows_.read_rows(read, region, survivors)};
}

#undef CUT_READER_TEMPLATE
#undef CUT_READER

#endif
