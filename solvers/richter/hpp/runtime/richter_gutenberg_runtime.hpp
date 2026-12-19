#ifndef RICHTER_GUTENBERG_RUNTIME_HPP
#define RICHTER_GUTENBERG_RUNTIME_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "value_objects/accuracy.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/registered_synthesizer.hpp"
#include "value_objects/registered_wire_proposer.hpp"
#include "value_objects/richter_gutenberg_manifest.hpp"
#include "value_objects/richter_gutenberg_settings.hpp"
#include "value_objects/sample.hpp"

// Gutenberg, the Richter solver over bits on shared syntax whose cuts may be rewired, as a caller drives it: start a
// model from the data, then search it for as many iterations as wanted, as often as wanted, reading the current and the
// best model, how general the current one is on any samples, and how often a cut was rewired and then written. The
// random and extending wire proposers are registered unless the settings leave them out (a limit of 0). A synthesizer
// or a wire proposer registered before starting is tried with the solver's own; it must stay alive while the runtime
// does.
struct richter_gutenberg_runtime {
    richter_gutenberg_runtime(std::vector<sample> samples, const richter_gutenberg_settings& settings);
    void add_synthesizer(registered_synthesizer added);
    void add_wire_proposer(registered_wire_proposer added);
    bool start();
    void search(size_t iterations);
    size_t size();
    std::string print() const;
    size_t best_size() const;
    size_t best_iteration() const;
    const std::string& best_printed() const;
    accuracy measure_accuracy(const std::vector<sample>& samples) const;
    size_t rewired() const;
    size_t rewired_written() const;
private:
    std::vector<sample> samples_;
    richter_gutenberg_manifest manifest_;
    std::shared_ptr<const function_definition> model_;
    size_t budget_;
};

#endif
