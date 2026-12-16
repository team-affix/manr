#ifndef EVALUATION_FAILURE_HPP
#define EVALUATION_FAILURE_HPP

#include <compare>

// Why an evaluation was abandoned, thrown by value. These are limits, not results: a partial function returns an
// optional. The rows of a call ran out of steps (all at once), or a primitive refused to build a value past its size
// limit.
struct evaluation_failure {
    enum struct reason_t { step_budget_exhausted, size_limit_exceeded };

    reason_t reason;
    auto operator<=>(const evaluation_failure&) const = default;
};

#endif
