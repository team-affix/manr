#ifndef CUT_RECORD_EXTRACTOR_HPP
#define CUT_RECORD_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "infrastructure/step_charger.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/record.hpp"

// Extracts a cut's records in one invocation of its body, after its syntax was extracted: the interior's records move
// into a new, accepted invocation of the helper, under their copies' IDs, on the inputs the cut saw there. The
// planted call's record owns it, gives what the cut gave, and takes one call and what the interior took.
template<typename IReplaceRecords, typename IMakeInvocation, typename ISetAccepted>
struct cut_record_extractor {
    cut_record_extractor(IReplaceRecords& replace_records, IMakeInvocation& make_invocation,
                         ISetAccepted& set_accepted);
    void extract_records(const cut_row& row, const cut_region& region, const extracted_cut& made);
private:
    IReplaceRecords& replace_records_;
    IMakeInvocation& make_invocation_;
    ISetAccepted& set_accepted_;
};

#define CUT_RECORD_EXTRACTOR_TEMPLATE \
    template<typename IReplaceRecords, typename IMakeInvocation, typename ISetAccepted>
#define CUT_RECORD_EXTRACTOR cut_record_extractor<IReplaceRecords, IMakeInvocation, ISetAccepted>

CUT_RECORD_EXTRACTOR_TEMPLATE
CUT_RECORD_EXTRACTOR::cut_record_extractor(IReplaceRecords& replace_records, IMakeInvocation& make_invocation,
                                           ISetAccepted& set_accepted)
    : replace_records_(replace_records)
    , make_invocation_(make_invocation)
    , set_accepted_(set_accepted) {}

CUT_RECORD_EXTRACTOR_TEMPLATE
void CUT_RECORD_EXTRACTOR::extract_records(const cut_row& row, const cut_region& region, const extracted_cut& made) {
    std::vector<record> taken = replace_records_.replace_records(
        *row.row, region, made.planted,
        record{.output = row.seen.output, .steps = k_call_steps + row.freed_steps, .subcalls = {}});

    std::unique_ptr<invocation, invocation_releaser> helper_row =
        make_invocation_.make_invocation(made.helper_body, row.seen.inputs);
    set_accepted_.set_accepted(helper_row.get());
    for (size_t index = 0; index < taken.size(); ++index)
        helper_row->place_record(made.copied[index].second, std::move(taken[index]));
    for (size_t index = 0; index < made.edge_params.size(); ++index)
        helper_row->place_record(made.edge_params[index],
                                 record{.output = row.seen.inputs[index], .steps = 0, .subcalls = {}});
    row.row->attach_subcall(made.planted.call_node, std::move(helper_row));
}

#undef CUT_RECORD_EXTRACTOR_TEMPLATE
#undef CUT_RECORD_EXTRACTOR

#endif
