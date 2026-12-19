#include "runtime/richter_decomposing_runtime.hpp"
#include <utility>
#include "infrastructure/model_tracer.hpp"
#include "debug_assert.hpp"

// Registers the decomposing synthesizer after the solver's own.
richter_decomposing_runtime::richter_decomposing_runtime(std::vector<sample> samples,
                                                         const richter_decomposing_settings& settings)
    : samples_(std::move(samples))
    , manifest_(settings)
    , model_(nullptr)
    , budget_(settings.dag.richter.budget) {
    manifest_.dag_.synthesizer_registry_.add_synthesizer(
        manifest_.decomposing_eraser_.erase_synthesizer(manifest_.decomposing_synthesizer_));
}

void richter_decomposing_runtime::add_synthesizer(registered_synthesizer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.dag_.synthesizer_registry_.add_synthesizer(added);
}

bool richter_decomposing_runtime::start() {
    model_ = manifest_.dag_.model_synthesizer_.synthesize_model(samples_, budget_);
    if (model_ == nullptr) return false;
    if (manifest_.dag_.model_tracer_.trace_model(*model_, samples_, budget_)) return true;
    model_ = nullptr;
    return false;
}

void richter_decomposing_runtime::search(size_t iterations) {
    DEBUG_ASSERT(model_ != nullptr);
    manifest_.dag_.model_searcher_.search_model(*model_, iterations);
}

size_t richter_decomposing_runtime::size() {
    return manifest_.dag_.size_counter_.count_size(*model_->expression);
}

std::string richter_decomposing_runtime::print() const {
    return manifest_.dag_.model_printer_.print_model(*model_);
}

size_t richter_decomposing_runtime::best_size() const {
    return manifest_.dag_.best_model_store_.get_size();
}

size_t richter_decomposing_runtime::best_iteration() const {
    return manifest_.dag_.best_model_store_.get_iteration();
}

const std::string& richter_decomposing_runtime::best_printed() const {
    return manifest_.dag_.best_model_store_.get_printed();
}

accuracy richter_decomposing_runtime::measure_accuracy(const std::vector<sample>& samples) const {
    return manifest_.dag_.accuracy_measurer_.measure_accuracy(*model_, samples);
}
