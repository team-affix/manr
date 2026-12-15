#ifndef RECORD_EXTRACTOR_HPP
#define RECORD_EXTRACTOR_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/step_charger.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/extracted_cut.hpp"

// Extracts a cut's records in one evaluation of its expression, after its syntax was extracted: the interior's
// records move into a new evaluation of the helper, under their copies' IDs, on the inputs the cut saw there. The
// new call's record owns it, gives what the cut gave, and is charged the call's step.
template<typename IReplaceRecords>
struct record_extractor {
    record_extractor(IReplaceRecords& replace_records);
    void extract_records(const cut_row& row, const cut_region& region, const extracted_cut& made) const;
private:
    IReplaceRecords& replace_records_;
};

#define RECORD_EXTRACTOR_TEMPLATE template<typename IReplaceRecords>
#define RECORD_EXTRACTOR record_extractor<IReplaceRecords>

RECORD_EXTRACTOR_TEMPLATE
RECORD_EXTRACTOR::record_extractor(IReplaceRecords& replace_records)
    : replace_records_(replace_records) {}

RECORD_EXTRACTOR_TEMPLATE
void RECORD_EXTRACTOR::extract_records(const cut_row& row, const cut_region& region, const extracted_cut& made) const {
    std::vector<record> taken = replace_records_.replace_records(
        *row.evaluation, region, made.call,
        record{.output = row.example.output, .steps = k_call_steps, .evaluations = {}});
    std::unique_ptr<evaluation> helper_evaluation = std::make_unique<evaluation>(
        evaluation{
            .expression = made.helper->expression, .arguments = row.example.inputs, .records = {}, .owners = {}});
    for (size_t index = 0; index < taken.size(); ++index) {
        if (!taken[index].evaluations.empty()) helper_evaluation->owners.insert(made.copied[index].second);
        helper_evaluation->records.emplace(made.copied[index].second, std::move(taken[index]));
    }
    for (size_t index = 0; index < made.edge_params.size(); ++index)
        helper_evaluation->records.emplace(made.edge_params[index],
                                           record{.output = row.example.inputs[index], .steps = 0, .evaluations = {}});
    row.evaluation->records.at(made.call.call_node).evaluations.push_back(std::move(helper_evaluation));
    row.evaluation->owners.insert(made.call.call_node);
}

#undef RECORD_EXTRACTOR_TEMPLATE
#undef RECORD_EXTRACTOR

#endif
