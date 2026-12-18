#include "runtime/richter_annealing_runtime.hpp"
#include <utility>
#include "infrastructure/model_tracer.hpp"
#include "debug_assert.hpp"


richter_annealing_runtime::richter_annealing_runtime(std::vector<sample> samples, const richter_annealing_settings& settings)
    : samples_(std::move(samples))
    , manifest_(settings)
    , model_(nullptr)
    , budget_(settings.richter.budget) {}

void richter_annealing_runtime::add_synthesizer(registered_synthesizer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.richter_.synthesizer_registry_.add_synthesizer(added);
}

bool richter_annealing_runtime::start() {
    model_ = manifest_.richter_.model_synthesizer_.synthesize_model(samples_, budget_);
    if (model_ == nullptr) return false;
    if (manifest_.richter_.model_tracer_.trace_model(*model_, samples_, budget_)) return true;
    model_ = nullptr;
    return false;
}

void richter_annealing_runtime::search(size_t iterations) {
    DEBUG_ASSERT(model_ != nullptr);
    manifest_.annealing_searcher_.search_model(*model_, iterations);
}

size_t richter_annealing_runtime::size() {
    return manifest_.richter_.size_counter_.count_size(*model_->expression);
}

std::string richter_annealing_runtime::print() const {
    return manifest_.richter_.model_printer_.print_model(*model_);
}

size_t richter_annealing_runtime::best_size() const {
    return manifest_.richter_.best_model_store_.get_size();
}

size_t richter_annealing_runtime::best_iteration() const {
    return manifest_.richter_.best_model_store_.get_iteration();
}

const std::string& richter_annealing_runtime::best_printed() const {
    return manifest_.richter_.best_model_store_.get_printed();
}

accuracy richter_annealing_runtime::measure_accuracy(const std::vector<sample>& samples) const {
    return manifest_.richter_.accuracy_measurer_.measure_accuracy(*model_, samples);
}
