#ifndef RICHTER_BENIOFF_RUNTIME_HPP
#define RICHTER_BENIOFF_RUNTIME_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "value_objects/accuracy.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/registered_synthesizer.hpp"
#include "value_objects/registered_wire_proposer.hpp"
#include "value_objects/richter_benioff_manifest.hpp"
#include "value_objects/richter_benioff_settings.hpp"
#include "value_objects/sample.hpp"

// Benioff, the moves of the solver over shared syntax made on one model that may go back to a checkpoint, as a
// caller drives it: start a model from the data, then search it for as many moves as wanted, as often as wanted,
// reading the current model, the best model and how general the best is on any samples. A synthesizer or a wire
// proposer registered before starting is tried with the solver's own; it must stay alive while the runtime does.
struct richter_benioff_runtime {
    richter_benioff_runtime(std::vector<sample> samples, const richter_benioff_settings& settings);
    void add_synthesizer(registered_synthesizer added);
    void add_wire_proposer(registered_wire_proposer added);
    bool start();
    void search(size_t moves);
    size_t size();
    std::string print() const;
    size_t best_size() const;
    size_t best_iteration() const;
    const std::string& best_printed() const;
    accuracy measure_accuracy(const std::vector<sample>& samples) const;
private:
    std::vector<sample> samples_;
    richter_benioff_manifest manifest_;
    std::shared_ptr<const function_definition> model_;
    size_t budget_;
};

#endif
