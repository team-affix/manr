#ifndef CUT_RECORD_EXTRACTOR_HPP
#define CUT_RECORD_EXTRACTOR_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/record.hpp"
#include "debug_assert.hpp"

// Extracts a cut's records in one invocation of its body, after its syntax was extracted: the interior's records move
// into a new, accepted invocation of the helper, under their copies' IDs, which the planted call's record owns. The
// call's record gives what the cut gave and counts the steps the interior took; the step of the call itself is not
// counted here. Returns the helper's invocation.
template<typename IReplaceRecords, typename IMakeInvocation, typename IAcceptInvocation>
struct cut_record_extractor {
    cut_record_extractor(IReplaceRecords& replace_records, IMakeInvocation& make_invocation,
                         IAcceptInvocation& accept_invocation);
    invocation* extract_records(invocation& row, const cut& extracted, const cut_region& region,
                                const extracted_cut& made);
private:
    IReplaceRecords& replace_records_;
    IMakeInvocation& make_invocation_;
    IAcceptInvocation& accept_invocation_;
};

#define CUT_RECORD_EXTRACTOR_TEMPLATE \
    template<typename IReplaceRecords, typename IMakeInvocation, typename IAcceptInvocation>
#define CUT_RECORD_EXTRACTOR cut_record_extractor<IReplaceRecords, IMakeInvocation, IAcceptInvocation>

CUT_RECORD_EXTRACTOR_TEMPLATE
CUT_RECORD_EXTRACTOR::cut_record_extractor(IReplaceRecords& replace_records, IMakeInvocation& make_invocation,
                                           IAcceptInvocation& accept_invocation)
    : replace_records_(replace_records)
    , make_invocation_(make_invocation)
    , accept_invocation_(accept_invocation) {}

CUT_RECORD_EXTRACTOR_TEMPLATE
invocation* CUT_RECORD_EXTRACTOR::extract_records(invocation& row, const cut& extracted, const cut_region& region,
                                                  const extracted_cut& made) {
    std::vector<std::any> arguments;
    for (const node_id edge : region.edges)
        arguments.push_back(row.get_record(edge).output);
    if (region.reads_arguments)
        arguments.insert(arguments.end(), row.get_arguments().begin(), row.get_arguments().end());
    record call_record{.output = row.get_record(extracted.root).output, .steps = 0, .subcalls = {}};
    for (const node_id inside : region.interior)
        call_record.steps += row.get_record(inside).steps;

    std::vector<record> taken = replace_records_.replace_records(row, region, made.planted, std::move(call_record));
    std::unique_ptr<invocation, invocation_releaser> helper_row =
        make_invocation_.make_invocation(made.helper_body, arguments);
    accept_invocation_.accept_invocation(helper_row.get());
    DEBUG_ASSERT(taken.size() == made.copied.size());
    for (size_t index = 0; index < taken.size(); ++index) {
        DEBUG_ASSERT(made.copied[index].first == region.interior[index]);
        helper_row->place_record(made.copied[index].second, std::move(taken[index]));
    }
    for (size_t index = 0; index < made.edge_params.size(); ++index)
        helper_row->place_record(made.edge_params[index],
                                 record{.output = arguments[index], .steps = 0, .subcalls = {}});

    invocation* const attached = helper_row.get();
    row.attach_subcall(made.planted.call_node, std::move(helper_row));
    return attached;
}

#undef CUT_RECORD_EXTRACTOR_TEMPLATE
#undef CUT_RECORD_EXTRACTOR

#endif
