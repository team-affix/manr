#ifndef RICHTER_CORE_RUNTIME_HPP
#define RICHTER_CORE_RUNTIME_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <vector>
#include "infrastructure/exhaustive_stopper.hpp"
#include "infrastructure/core_collector_chooser.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/richter_manifest.hpp"

// Drives the Richter solver on the core alone, best-improvement: candidates are the constant, the projections,
// affine constants and enumerated terms, so every step is a cut replacement the core finds. Solve some examples, then
// print, measure or run the model found.
struct richter_core_runtime {
    richter_core_runtime(size_t loop_body_size = k_richter_default_loop_body_size,
                         size_t program_size = k_richter_default_program_size);
    bool solve(const std::vector<example>& examples, const std::vector<std::type_index>& input_types,
               std::type_index output_type);
    std::string print() const;
    size_t count_nodes() const;
    std::any run(std::vector<std::any> inputs) const;
private:
    richter_manifest<exhaustive_stopper, core_collector_chooser> manifest_;
    std::shared_ptr<const function_definition> model_;
};

#endif
