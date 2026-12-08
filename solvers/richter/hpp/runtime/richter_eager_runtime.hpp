#ifndef RICHTER_EAGER_RUNTIME_HPP
#define RICHTER_EAGER_RUNTIME_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <vector>
#include "infrastructure/eager_stopper.hpp"
#include "infrastructure/full_collector_chooser.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/richter_manifest.hpp"

// Drives the Richter solver, first-improvement: every step takes the first replacement that saves anything. Solve some examples, then print, measure or run the model found.
struct richter_eager_runtime {
    richter_eager_runtime(size_t loop_body_size = k_richter_default_loop_body_size,
                          size_t program_size = k_richter_default_program_size);
    bool solve(const std::vector<example>& examples, const std::vector<std::type_index>& input_types,
               std::type_index output_type);
    std::string print() const;
    size_t count_nodes() const;
    std::any run(std::vector<std::any> inputs) const;
private:
    richter_manifest<eager_stopper, full_collector_chooser> manifest_;
    std::shared_ptr<const function_definition> model_;
};

#endif
