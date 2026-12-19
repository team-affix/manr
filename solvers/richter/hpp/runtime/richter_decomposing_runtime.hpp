#ifndef RICHTER_DECOMPOSING_RUNTIME_HPP
#define RICHTER_DECOMPOSING_RUNTIME_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "value_objects/accuracy.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/registered_synthesizer.hpp"
#include "value_objects/richter_decomposing_manifest.hpp"
#include "value_objects/richter_decomposing_settings.hpp"
#include "value_objects/sample.hpp"

// The Richter solver over bits on shared syntax with the decomposing synthesizer tried after its own, as a caller
// drives it: start a model from the data, then search it for as many iterations as wanted, as often as wanted,
// reading the current and the best model and how general the current one is on any samples. A synthesizer registered before starting is tried with the solver's own, at the start
// and at every cut; it must stay alive while the runtime does.
struct richter_decomposing_runtime {
    richter_decomposing_runtime(std::vector<sample> samples, const richter_decomposing_settings& settings);
    void add_synthesizer(registered_synthesizer added);
    bool start();
    void search(size_t iterations);
    size_t size();
    std::string print() const;
    size_t best_size() const;
    size_t best_iteration() const;
    const std::string& best_printed() const;
    accuracy measure_accuracy(const std::vector<sample>& samples) const;
private:
    std::vector<sample> samples_;
    richter_decomposing_manifest manifest_;
    std::shared_ptr<const function_definition> model_;
    size_t budget_;
};

#endif
