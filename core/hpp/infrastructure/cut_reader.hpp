#ifndef CUT_READER_HPP
#define CUT_READER_HPP

#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_trace.hpp"

// Reads a cut off the trace: its region, its signature, and its rows over the accepted invocations of its body.
template<typename IFindRegion, typename IFindSignature, typename IGetBodyInvocations, typename IReadRows>
struct cut_reader {
    cut_reader(IFindRegion& find_region, IFindSignature& find_signature, IGetBodyInvocations& get_body_invocations,
               IReadRows& read_rows);
    cut_trace read_cut(const cut& read);
private:
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IGetBodyInvocations& get_body_invocations_;
    IReadRows& read_rows_;
};

#define CUT_READER_TEMPLATE \
    template<typename IFindRegion, typename IFindSignature, typename IGetBodyInvocations, typename IReadRows>
#define CUT_READER cut_reader<IFindRegion, IFindSignature, IGetBodyInvocations, IReadRows>

CUT_READER_TEMPLATE
CUT_READER::cut_reader(IFindRegion& find_region, IFindSignature& find_signature,
                       IGetBodyInvocations& get_body_invocations, IReadRows& read_rows)
    : find_region_(find_region)
    , find_signature_(find_signature)
    , get_body_invocations_(get_body_invocations)
    , read_rows_(read_rows) {}

CUT_READER_TEMPLATE
cut_trace CUT_READER::read_cut(const cut& read) {
    cut_region region = find_region_.find_region(read);
    cut_trace trace{.traced = read,
                    .region = region,
                    .signature = find_signature_.find_signature(read, region),
                    .rows = read_rows_.read_rows(read, region, get_body_invocations_.get_body_invocations(read.body))};
    return trace;
}

#undef CUT_READER_TEMPLATE
#undef CUT_READER

#endif
