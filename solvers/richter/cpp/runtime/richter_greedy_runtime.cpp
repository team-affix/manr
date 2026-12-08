#include "runtime/richter_greedy_runtime.hpp"

#include "value_objects/evaluation.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

richter_greedy_runtime::richter_greedy_runtime(size_t loop_body_size, size_t program_size)
    : manifest_(loop_body_size, program_size)
    , model_() {}

bool richter_greedy_runtime::solve(const std::vector<example>& examples, const std::vector<std::type_index>& input_types,
                             std::type_index output_type) {
    function_signature signature{.parameter_types = {},
                                 .return_type = manifest_.types_.intern(type{.content = output_type})};
    for (const std::type_index input_type : input_types)
        signature.parameter_types.push_back(manifest_.types_.intern(type{.content = input_type}));
    model_ = manifest_.model_solver_.solve(signature, examples, k_core_default_budget);
    return model_ != nullptr;
}

std::string richter_greedy_runtime::print() const {
    return manifest_.model_printer_.print_model(*model_);
}

size_t richter_greedy_runtime::count_nodes() const {
    return manifest_.size_counter_.count_size(*model_->expression);
}

std::any richter_greedy_runtime::run(std::vector<std::any> inputs) const {
    record scratch{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = k_core_default_budget;
    return model_->callable(scratch, remaining_steps, inputs.data());
}
