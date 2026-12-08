#include "infrastructure/step_counter.hpp"

size_t step_counter::count_steps(const record& counted) const {
    size_t steps = counted.steps;
    for (const std::unique_ptr<evaluation>& owned : counted.evaluations)
        for (const auto& [id, inner] : owned->records)
            steps += count_steps(inner);
    return steps;
}
