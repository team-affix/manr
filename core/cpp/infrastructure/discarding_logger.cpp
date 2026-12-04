#include "infrastructure/discarding_logger.hpp"

void discarding_logger::log_output(body_id, const node*, const std::any&) {}

void discarding_logger::log_arguments(body_id, const std::vector<std::any>&) {}
