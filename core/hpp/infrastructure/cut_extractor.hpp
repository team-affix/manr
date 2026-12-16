#ifndef CUT_EXTRACTOR_HPP
#define CUT_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "infrastructure/step_charger.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/extracted_cut.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// Extracts a cut into a helper, with no evaluation: a law, the mirror image of inlining a call. The cut's syntax
// moves into a new expression and a call to it takes its place; in every evaluation of the cut's expression, none
// excepted since nothing is removed, the interior's records move into an evaluation of the helper. Each evaluation
// then spends one call more on each of its rows, and its trace record that many steps more. Returns the helper's
// definition, or null, changing nothing, when a trace record does not have a step left for each such evaluation.
template<typename IFindRegion, typename IFindSignature, typename IGetRecords, typename IFindEvaluations,
         typename IReadRows, typename IFindSlack, typename IExtractSyntax, typename IExtractRecords,
         typename IGetSteps, typename ISetSteps>
struct cut_extractor {
    cut_extractor(IFindRegion& find_region, IFindSignature& find_signature, IGetRecords& get_records,
                  IFindEvaluations& find_evaluations, IReadRows& read_rows, IFindSlack& find_slack,
                  IExtractSyntax& extract_syntax, IExtractRecords& extract_records, IGetSteps& get_steps,
                  ISetSteps& set_steps);
    std::shared_ptr<const function_definition> try_extract_cut(const cut& extracted, std::string name);
private:
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    IGetRecords& get_records_;
    IFindEvaluations& find_evaluations_;
    IReadRows& read_rows_;
    IFindSlack& find_slack_;
    IExtractSyntax& extract_syntax_;
    IExtractRecords& extract_records_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
};

#define CUT_EXTRACTOR_TEMPLATE                                                                                   \
    template<typename IFindRegion, typename IFindSignature, typename IGetRecords, typename IFindEvaluations,    \
             typename IReadRows, typename IFindSlack, typename IExtractSyntax, typename IExtractRecords,   \
             typename IGetSteps, typename ISetSteps>
#define CUT_EXTRACTOR                                                                                            \
    cut_extractor<IFindRegion, IFindSignature, IGetRecords, IFindEvaluations, IReadRows, IFindSlack,            \
                  IExtractSyntax, IExtractRecords, IGetSteps, ISetSteps>

CUT_EXTRACTOR_TEMPLATE
CUT_EXTRACTOR::cut_extractor(IFindRegion& find_region, IFindSignature& find_signature, IGetRecords& get_records,
                             IFindEvaluations& find_evaluations, IReadRows& read_rows, IFindSlack& find_slack,
                             IExtractSyntax& extract_syntax, IExtractRecords& extract_records,
                             IGetSteps& get_steps, ISetSteps& set_steps)
    : find_region_(find_region)
    , find_signature_(find_signature)
    , get_records_(get_records)
    , find_evaluations_(find_evaluations)
    , read_rows_(read_rows)
    , find_slack_(find_slack)
    , extract_syntax_(extract_syntax)
    , extract_records_(extract_records)
    , get_steps_(get_steps)
    , set_steps_(set_steps) {}

CUT_EXTRACTOR_TEMPLATE
std::shared_ptr<const function_definition> CUT_EXTRACTOR::try_extract_cut(const cut& extracted, std::string name) {
    const cut_region region = find_region_.find_region(extracted);
    std::vector<cut_row> rows;
    for (record& root : get_records_.get_records()) {
        const std::vector<cut_row> read = read_rows_.read_rows(
            extracted, region, root, find_evaluations_.find_evaluations(root, extracted.expression, {}));
        rows.insert(rows.end(), read.begin(), read.end());
    }
    std::unordered_map<const record*, size_t> added_steps;
    for (const cut_row& row : rows)
        added_steps[row.trace_record] += k_call_steps;
    for (const auto& [root, steps] : added_steps)
        if (find_slack_.find_slack(*root) < steps) return nullptr;
    const function_signature signature = find_signature_.find_signature(extracted, region);
    const extracted_cut made = extract_syntax_.extract_syntax(extracted, region, signature, std::move(name));
    for (const cut_row& row : rows)
        extract_records_.extract_records(row, region, made);
    for (const auto& [root, steps] : added_steps)
        set_steps_.set_steps(*root, get_steps_.get_steps(*root) + steps);
    return made.helper;
}

#undef CUT_EXTRACTOR_TEMPLATE
#undef CUT_EXTRACTOR

#endif
