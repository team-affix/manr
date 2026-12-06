#ifndef STEP_PROPAGATOR_HPP
#define STEP_PROPAGATOR_HPP

#include <cstddef>
#include "infrastructure/invocation.hpp"
#include "value_objects/call_site.hpp"
#include "value_objects/record.hpp"
#include "debug_assert.hpp"

// Tells everything above an invocation that it now takes `added` more steps and `removed` fewer: the record that owns
// it, the record that owns that one's invocation, and so on up to the data row, whose slack shrinks by the same.
template<typename IGetSlack, typename ISetSlack>
struct step_propagator {
    step_propagator(IGetSlack& get_slack, ISetSlack& set_slack);
    void propagate_steps(invocation& from, size_t added, size_t removed);
private:
    IGetSlack& get_slack_;
    ISetSlack& set_slack_;
};

#define STEP_PROPAGATOR_TEMPLATE template<typename IGetSlack, typename ISetSlack>
#define STEP_PROPAGATOR step_propagator<IGetSlack, ISetSlack>

STEP_PROPAGATOR_TEMPLATE
STEP_PROPAGATOR::step_propagator(IGetSlack& get_slack, ISetSlack& set_slack)
    : get_slack_(get_slack)
    , set_slack_(set_slack) {}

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
    const size_t slack = get_slack_.get_slack(current);
    DEBUG_ASSERT(slack + removed >= added);
    set_slack_.set_slack(current, slack + removed - added);
}

#undef STEP_PROPAGATOR_TEMPLATE
#undef STEP_PROPAGATOR

#endif
