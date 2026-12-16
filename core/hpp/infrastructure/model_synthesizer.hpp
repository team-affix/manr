#ifndef MODEL_SYNTHESIZER_HPP
#define MODEL_SYNTHESIZER_HPP

#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/sample.hpp"
#include "value_objects/term.hpp"

// Synthesizes a start model eagerly from the data: for each output bit, every registered synthesizer proposes a
// function of the input bits from the rows of that bit, and the smallest that fits every row within the budget is
// kept. The kept trees become the roots of one model, in output order. Returns null when some bit has none.
template<typename IDeduplicate, typename ICollectCandidates, typename ITransposeExamples, typename IFitColumns,
         typename ICountSize, typename IReadTerms, typename IWriteTerms, typename IMakeDefinition>
struct model_synthesizer {
    model_synthesizer(IDeduplicate& deduplicate, ICollectCandidates& collect_candidates,
                      ITransposeExamples& transpose_examples, IFitColumns& fit_columns, ICountSize& count_size,
                      IReadTerms& read_terms, IWriteTerms& write_terms, IMakeDefinition& make_definition);
    std::shared_ptr<const function_definition> synthesize_model(const std::vector<sample>& samples, size_t budget);
private:
    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    ITransposeExamples& transpose_examples_;
    IFitColumns& fit_columns_;
    ICountSize& count_size_;
    IReadTerms& read_terms_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
};

#define MODEL_SYNTHESIZER_TEMPLATE                                                                                   \
    template<typename IDeduplicate, typename ICollectCandidates, typename ITransposeExamples, typename IFitColumns,   \
             typename ICountSize, typename IReadTerms, typename IWriteTerms, typename IMakeDefinition>
#define MODEL_SYNTHESIZER                                                                                            \
    model_synthesizer<IDeduplicate, ICollectCandidates, ITransposeExamples, IFitColumns, ICountSize, IReadTerms,     \
                      IWriteTerms, IMakeDefinition>

MODEL_SYNTHESIZER_TEMPLATE
MODEL_SYNTHESIZER::model_synthesizer(IDeduplicate& deduplicate, ICollectCandidates& collect_candidates,
                                     ITransposeExamples& transpose_examples, IFitColumns& fit_columns,
                                     ICountSize& count_size, IReadTerms& read_terms, IWriteTerms& write_terms,
                                     IMakeDefinition& make_definition)
    : deduplicate_(deduplicate)
    , collect_candidates_(collect_candidates)
    , transpose_examples_(transpose_examples)
    , fit_columns_(fit_columns)
    , count_size_(count_size)
    , read_terms_(read_terms)
    , write_terms_(write_terms)
    , make_definition_(make_definition) {}

MODEL_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> MODEL_SYNTHESIZER::synthesize_model(const std::vector<sample>& samples,
                                                                              size_t budget) {
    if (samples.empty()) return nullptr;
    const size_t input_count = samples.front().inputs.size();
    const size_t output_count = samples.front().outputs.size();
    std::vector<term> roots;
    for (size_t output = 0; output < output_count; ++output) {
        std::vector<example> rows;
        for (const sample& seen : samples)
            rows.push_back(example{.inputs = seen.inputs, .output = seen.outputs[output]});
        const std::vector<example> seen_rows = deduplicate_.deduplicate(rows);
        const example_columns fitted_rows = transpose_examples_.transpose_examples(rows);
        std::shared_ptr<const function_definition> kept;
        size_t smallest = std::numeric_limits<size_t>::max();
        for (const std::shared_ptr<const function_definition>& candidate :
             collect_candidates_.collect_candidates(function_signature{.parameter_count = input_count}, seen_rows)) {
            if (candidate->expression == nullptr) continue;
            const size_t size = count_size_.count_size(*candidate->expression);
            if (size >= smallest) continue;
            size_t remaining_steps = budget;
            if (!fit_columns_.fit_columns(*candidate, fitted_rows, remaining_steps).has_value()) continue;
            kept = candidate;
            smallest = size;
        }
        if (kept == nullptr) return nullptr;
        roots.push_back(read_terms_.read_terms(*kept->expression).front());
    }
    return make_definition_.make_definition("model", write_terms_.write_terms(input_count, roots));
}

#undef MODEL_SYNTHESIZER_TEMPLATE
#undef MODEL_SYNTHESIZER

#endif
