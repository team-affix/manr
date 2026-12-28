#include "runtime/richter_aki_runtime.hpp"
#include <utility>
#include "debug_assert.hpp"

richter_aki_runtime::richter_aki_runtime(std::vector<sample> samples, const richter_aki_settings& settings)
    : samples_(std::move(samples))
    , manifest_(settings, samples_)
    , model_(nullptr)
    , budget_(settings.oldham.mallet.gutenberg.dag.richter.budget) {
    manifest_.oldham_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(
        manifest_.oldham_.minimum_eraser_.erase_proposer(manifest_.oldham_.minimum_wire_proposer_));
    if (settings.oldham.mallet.gutenberg.max_drawn_wires > 0)
        manifest_.oldham_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(
            manifest_.oldham_.mallet_.kanamori_.gutenberg_.random_eraser_.erase_proposer(
                manifest_.oldham_.mallet_.kanamori_.gutenberg_.random_wire_proposer_));
    if (settings.oldham.mallet.gutenberg.added_wires > 0)
        manifest_.oldham_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(
            manifest_.oldham_.mallet_.kanamori_.gutenberg_.extending_eraser_.erase_proposer(
                manifest_.oldham_.mallet_.kanamori_.gutenberg_.extending_wire_proposer_));
}

void richter_aki_runtime::add_synthesizer(registered_synthesizer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.synthesizer_registry_.add_synthesizer(added);
}

void richter_aki_runtime::add_wire_proposer(registered_wire_proposer added) {
    DEBUG_ASSERT(model_ == nullptr);
    manifest_.oldham_.mallet_.kanamori_.gutenberg_.wire_proposer_registry_.add_proposer(added);
}

bool richter_aki_runtime::start() {
    model_ = manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.model_synthesizer_.synthesize_model(samples_, budget_);
    if (model_ == nullptr) return false;
    if (!manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.model_tracer_.trace_model(*model_, samples_, budget_)) {
        model_ = nullptr;
        return false;
    }
    manifest_.root_model_store_.set_root(*model_->expression);
    return true;
}

void richter_aki_runtime::search(size_t episodes) {
    DEBUG_ASSERT(model_ != nullptr);
    for (size_t episode = 0; episode < episodes; ++episode)
        manifest_.episode_runner_.run_episode(*model_);
}

size_t richter_aki_runtime::size() {
    return manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.size_counter_.count_size(*model_->expression);
}

std::string richter_aki_runtime::print() const {
    return manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.model_printer_.print_model(*model_);
}

size_t richter_aki_runtime::best_size() const {
    return manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_.get_size();
}

size_t richter_aki_runtime::best_iteration() const {
    return manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_.get_iteration();
}

const std::string& richter_aki_runtime::best_printed() const {
    return manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.best_model_store_.get_printed();
}

accuracy richter_aki_runtime::measure_accuracy(const std::vector<sample>& samples) const {
    const std::shared_ptr<const function_definition>& best = manifest_.best_model_.get_model();
    const function_definition& measured = best != nullptr ? *best : *model_;
    return manifest_.oldham_.mallet_.kanamori_.gutenberg_.dag_.accuracy_measurer_.measure_accuracy(measured, samples);
}
