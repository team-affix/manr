#include "infrastructure/root_finder.hpp"

invocation* root_finder::find_root(invocation& from) const {
    invocation* root = &from;
    while (root->get_site().caller != nullptr)
        root = root->get_site().caller;
    return root;
}
