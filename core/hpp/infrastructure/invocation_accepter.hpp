#ifndef INVOCATION_ACCEPTER_HPP
#define INVOCATION_ACCEPTER_HPP

#include <memory>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"

// Accepts an invocation and everything it called: prospective work that is kept becomes real, all of it at once.
template<typename ISetAccepted>
struct invocation_accepter {
    invocation_accepter(ISetAccepted& set_accepted);
    void accept_invocation(invocation& accepted);
private:
    ISetAccepted& set_accepted_;
};

#define INVOCATION_ACCEPTER_TEMPLATE template<typename ISetAccepted>
#define INVOCATION_ACCEPTER invocation_accepter<ISetAccepted>

INVOCATION_ACCEPTER_TEMPLATE
INVOCATION_ACCEPTER::invocation_accepter(ISetAccepted& set_accepted)
    : set_accepted_(set_accepted) {}

INVOCATION_ACCEPTER_TEMPLATE
void INVOCATION_ACCEPTER::accept_invocation(invocation& accepted) {
    set_accepted_.set_accepted(&accepted);
    for (const auto& [node, kept] : accepted.get_records())
        for (const std::unique_ptr<invocation, invocation_releaser>& subcall : kept.subcalls)
            accept_invocation(*subcall);
}

#undef INVOCATION_ACCEPTER_TEMPLATE
#undef INVOCATION_ACCEPTER

#endif
