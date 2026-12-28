#include "runtime/richter_oldham_runtime.hpp"
#include <utility>
#include "infrastructure/model_tracer.hpp"
#include "debug_assert.hpp"

richter_oldham_runtime::richter_oldham_runtime(std::vector<sample> samples,
                                                 const richter_oldham_settings& settings)
    : samples_(std::move(samples))
    , manifest_(settings)
    , model_(nullptr)
    , budget_(settings.mallet.gutenberg.dag.richter.budget) {
    manifest_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(
        manifest_.minimum_eraser_.erase_proposer(manifest_.minimum_wire_proposer_));
    if (settings.mallet.gutenberg.max_drawn_wires > 0)
        manifest_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(
            manifest_.mallet_.kanamori_.gutenberg_.random_eraser_.erase_proposer(
                manifest_.mallet_.kanamori_.gutenberg_.random_wire_proposer_));
    if (settings.mallet.gutenberg.added_wires > 0)
        manifest_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(
            manifest_.mallet_.kanamori_.gutenberg_.extending_eraser_.erase_proposer(
                manifest_.mallet_.kanamori_.gutenberg_.extending_wire_proposer_));
}

void richter_oldham_runtime::add_synthesizer(registered_synthesizer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.mallet_.kanamori_.gutenberg_.dag_.synthesizer_registry_.add_synthesizer(added);
}

void richter_oldham_runtime::add_wire_proposer(registered_wire_proposer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(added);
}

bool richter_oldham_runtime::start() {
    model_ = manifest_.mallet_.kanamori_.gutenberg_.dag_.model_synthesizer_.synthesize_model(samples_, budget_);
    if (model_ == nullptr) return false;
    if (manifest_.mallet_.kanamori_.gutenberg_.dag_.model_tracer_.trace_model(*model_, samples_, budget_)) return true;
    model_ = nullptr;
    return false;
}

void richter_oldham_runtime::search(size_t iterations) {
    DEBUG_ASSERT(model_ != nullptr);
    manifest_.mallet_.model_searcher_.search_model(*model_, iterations);
}

size_t richter_oldham_runtime::size() {
    return manifest_.mallet_.kanamori_.gutenberg_.dag_.size_counter_.count_size(*model_->expression);
}

std::string richter_oldham_runtime::print() const {
    return manifest_.mallet_.kanamori_.gutenberg_.dag_.model_printer_.print_model(*model_);
}

size_t richter_oldham_runtime::best_size() const {
    return manifest_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_.get_size();
}

size_t richter_oldham_runtime::best_iteration() const {
    return manifest_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_.get_iteration();
}

const std::string& richter_oldham_runtime::best_printed() const {
    return manifest_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_.get_printed();
}

accuracy richter_oldham_runtime::measure_accuracy(const std::vector<sample>& samples) const {
    return manifest_.mallet_.kanamori_.gutenberg_.dag_.accuracy_measurer_.measure_accuracy(*model_, samples);
}

size_t richter_oldham_runtime::rewired() const {
    return manifest_.mallet_.kanamori_.gutenberg_.rewiring_store_.get_rewired();
}

size_t richter_oldham_runtime::rewired_written() const {
    return manifest_.mallet_.kanamori_.gutenberg_.rewiring_store_.get_written();
}
