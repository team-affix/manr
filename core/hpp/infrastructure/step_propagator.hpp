#ifndef STEP_PROPAGATOR_HPP
#define STEP_PROPAGATOR_HPP

#include <cstddef>
#include "infrastructure/invocation.hpp"
#include "value_objects/call_site.hpp"
#include "value_objects/record.hpp"
#include "debug_assert.hpp"

// Tells everything above an invocation that it now takes `added` more steps and `removed` fewer: the record that owns
// it, the record that owns that one's invocation, and so on up to the data row. Whether a data row stays within its
// budget is not decided here: a write changes several rows of one data row, and only their sum was shown to fit.
template<typename IGetSteps, typename ISetSteps>
struct step_propagator {
    step_propagator(IGetSteps& get_steps, ISetSteps& set_steps);
    void propagate_steps(invocation& from, size_t added, size_t removed);
private:
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
};

#define STEP_PROPAGATOR_TEMPLATE template<typename IGetSteps, typename ISetSteps>
#define STEP_PROPAGATOR step_propagator<IGetSteps, ISetSteps>

STEP_PROPAGATOR_TEMPLATE
STEP_PROPAGATOR::step_propagator(IGetSteps& get_steps, ISetSteps& set_steps)
    : get_steps_(get_steps)
    , set_steps_(set_steps) {}

STEP_PROPAGATOR_TEMPLATE
void STEP_PROPAGATOR::propagate_steps(invocation& from, size_t added, size_t removed) {
    invocation* current = &from;
    while (current->get_site().caller != nullptr) {
        const call_site site = current->get_site();
        record& owner = site.caller->get_record(site.node);
        DEBUG_ASSERT(owner.steps + added >= removed);
        owner.steps = owner.steps + added - removed;
        current = site.caller;
    }
    const size_t steps = get_steps_.get_steps(current);
    DEBUG_ASSERT(steps + added >= removed);
    set_steps_.set_steps(current, steps + added - removed);
}

#undef STEP_PROPAGATOR_TEMPLATE
#undef STEP_PROPAGATOR

#endif
