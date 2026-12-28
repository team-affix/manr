#ifndef MARKING_PUSHER_HPP
#define MARKING_PUSHER_HPP

#include <cstdint>

// Pushes a node of the search tree onto the episode's path and marks where in the episode it was reached.
template<typename IPushNode, typename IMarkNode>
struct marking_pusher {
    marking_pusher(IPushNode& push_node, IMarkNode& mark_node);
    void push(const uint64_t& node);
private:
    IPushNode& push_node_;
    IMarkNode& mark_node_;
};

#define MARKING_PUSHER_TEMPLATE template<typename IPushNode, typename IMarkNode>
#define MARKING_PUSHER marking_pusher<IPushNode, IMarkNode>

MARKING_PUSHER_TEMPLATE
MARKING_PUSHER::marking_pusher(IPushNode& push_node, IMarkNode& mark_node)
    : push_node_(push_node)
    , mark_node_(mark_node) {}

MARKING_PUSHER_TEMPLATE
void MARKING_PUSHER::push(const uint64_t& node) {
    push_node_.push(node);
    mark_node_.mark_node(node);
}

#undef MARKING_PUSHER_TEMPLATE
#undef MARKING_PUSHER

#endif
