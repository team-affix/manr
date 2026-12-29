#include "runtime/richter_benioff_runtime.hpp"
#include <utility>
#include "debug_assert.hpp"

richter_benioff_runtime::richter_benioff_runtime(std::vector<sample> samples, const richter_benioff_settings& settings)
    : samples_(std::move(samples))
    , manifest_(settings, samples_)
    , model_(nullptr)
    , budget_(settings.dag.richter.budget) {}

void richter_benioff_runtime::add_synthesizer(registered_synthesizer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.dag_.synthesizer_registry_.add_synthesizer(added);
    manifest_.synthesizer_registry_.add_synthesizer(added);
}

void richter_benioff_runtime::add_wire_proposer(registered_wire_proposer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.wire_proposer_registry_.add_proposer(added);
}

bool richter_benioff_runtime::start() {
    model_ = manifest_.dag_.model_synthesizer_.synthesize_model(samples_, budget_);
    if (model_ == nullptr) return false;
    if (!manifest_.dag_.model_tracer_.trace_model(*model_, samples_, budget_)) {
        model_ = nullptr;
        return false;
    }
    manifest_.dag_.model_indexer_.index_model(*model_->expression);
    return true;
}

void richter_benioff_runtime::search(size_t moves) {
    DEBUG_ASSERT(model_ != nullptr);
    manifest_.backtracking_runner_.run_moves(*model_, moves);
}

size_t richter_benioff_runtime::size() {
    return manifest_.dag_.size_counter_.count_size(*model_->expression);
}

std::string richter_benioff_runtime::print() const {
    return manifest_.dag_.model_printer_.print_model(*model_);
}

size_t richter_benioff_runtime::best_size() const {
    return manifest_.dag_.best_model_store_.get_size();
}

size_t richter_benioff_runtime::best_iteration() const {
    return manifest_.dag_.best_model_store_.get_iteration();
}

const std::string& richter_benioff_runtime::best_printed() const {
    return manifest_.dag_.best_model_store_.get_printed();
}

accuracy richter_benioff_runtime::measure_accuracy(const std::vector<sample>& samples) const {
    const std::shared_ptr<const function_definition>& best = manifest_.best_model_.get_model();
    const function_definition& measured = best != nullptr ? *best : *model_;
    return manifest_.dag_.accuracy_measurer_.measure_accuracy(measured, samples);
}
