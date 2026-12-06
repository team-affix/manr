#ifndef CUT_EXTRACTOR_HPP
#define CUT_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "infrastructure/invocation.hpp"
#include "infrastructure/step_charger.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// Extracts a cut into a helper, with no evaluation: a law, the mirror image of inlining a call. The cut's syntax moves
// into a new body and a call to it takes its place; in every invocation of the cut's body, none excepted since
// nothing is removed, the interior's records move into an invocation of the helper. Each row then spends one call
// more. Returns the helper's definition, or null, changing nothing, when a data row does not have a step left for
// each of its rows.
template<typename IFindRegion, typename IFindSignature, typename IGetAcceptedInvocations, typename IReadRows,
         typename IFindRoot, typename IFindSlack, typename IExtractSyntax, typename IExtractRecords,
         typename IPropagateSteps>
struct cut_extractor {
    cut_extractor(IFindRegion& find_region, IFindSignature& find_signature,
                  IGetAcceptedInvocations& get_accepted_invocations, IReadRows& read_rows, IFindRoot& find_root,
                  IFindSlack& find_slack, IExtractSyntax& extract_syntax, IExtractRecords& extract_records,
                  IPropagateSteps& propagate_steps);
    std::shared_ptr<const function_definition> try_extract_cut(const cut& extracted, std::string name);
private:
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IGetAcceptedInvocations& get_accepted_invocations_;
    IReadRows& read_rows_;
    IFindRoot& find_root_;
    IFindSlack& find_slack_;
    IExtractSyntax& extract_syntax_;
    IExtractRecords& extract_records_;
    IPropagateSteps& propagate_steps_;
};

#define CUT_EXTRACTOR_TEMPLATE                                                                              \
    template<typename IFindRegion, typename IFindSignature, typename IGetAcceptedInvocations, \
             typename IReadRows, typename IFindRoot, typename IFindSlack, typename IExtractSyntax, \
             typename IExtractRecords, typename IPropagateSteps>
#define CUT_EXTRACTOR                                                                                     \
    cut_extractor<IFindRegion, IFindSignature, IGetAcceptedInvocations, IReadRows, IFindRoot, IFindSlack, \
                  IExtractSyntax, IExtractRecords, IPropagateSteps>

CUT_EXTRACTOR_TEMPLATE
CUT_EXTRACTOR::cut_extractor(IFindRegion& find_region, IFindSignature& find_signature,
                             IGetAcceptedInvocations& get_accepted_invocations, IReadRows& read_rows,
                             IFindRoot& find_root, IFindSlack& find_slack, IExtractSyntax& extract_syntax,
                             IExtractRecords& extract_records, IPropagateSteps& propagate_steps)
    : find_region_(find_region)
    , find_signature_(find_signature)
    , get_accepted_invocations_(get_accepted_invocations)
    , read_rows_(read_rows)
    , find_root_(find_root)
    , find_slack_(find_slack)
    , extract_syntax_(extract_syntax)
    , extract_records_(extract_records)
    , propagate_steps_(propagate_steps) {}

CUT_EXTRACTOR_TEMPLATE
std::shared_ptr<const function_definition> CUT_EXTRACTOR::try_extract_cut(const cut& extracted, std::string name) {
    const cut_region region = find_region_.find_region(extracted);
    const std::vector<cut_row> rows =
        read_rows_.read_rows(extracted, region, get_accepted_invocations_.get_accepted_invocations(extracted.body));
    std::unordered_map<invocation*, size_t> added_steps;
    for (const cut_row& row : rows)
        added_steps[find_root_.find_root(*row.row)] += k_call_steps;
    for (const auto& [root, steps] : added_steps)
        if (find_slack_.find_slack(root) < steps) return nullptr;

    const function_signature signature = find_signature_.find_signature(extracted, region);
    const extracted_cut made = extract_syntax_.extract_syntax(extracted, region, signature, std::move(name));
    for (const cut_row& row : rows) {
        extract_records_.extract_records(row, region, made);
        propagate_steps_.propagate_steps(*row.row, k_call_steps, 0);
    }
    return made.helper;
}

#undef CUT_EXTRACTOR_TEMPLATE
#undef CUT_EXTRACTOR

#endif
