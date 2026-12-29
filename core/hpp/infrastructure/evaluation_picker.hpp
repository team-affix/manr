#ifndef EVALUATION_PICKER_HPP
#define EVALUATION_PICKER_HPP

#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"

// Picks the evaluations out of evaluations listed each with the trace record it is under, in the order listed.
struct evaluation_picker {
    evaluation_picker();
    std::vector<evaluation*> pick_evaluations(const std::vector<std::pair<evaluation*, record*>>& listed) const;
};

#endif
