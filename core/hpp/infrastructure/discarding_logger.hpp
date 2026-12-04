#ifndef DISCARDING_LOGGER_HPP
#define DISCARDING_LOGGER_HPP

#include <any>
#include <vector>
#include "value_objects/body_id.hpp"
#include "value_objects/node.hpp"

// A logger that keeps nothing. Injected into the evaluator for checking a candidate, so a check adds no rows.
struct discarding_logger {
    void log_output(body_id body, const node* e, const std::any& value);
    void log_arguments(body_id body, const std::vector<std::any>& arguments);
};

#endif
