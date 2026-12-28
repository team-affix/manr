#ifndef CHOICE_PATH_WALKER_HPP
#define CHOICE_PATH_WALKER_HPP

#include <cstddef>
#include <cstdint>

// Names the node of a search tree a choice leads to from a node: a number mixed from the node's and the choice's, so a
// node stands for the whole path of choices from the root, in a number however long the path.
template<typename IMixNumber>
struct choice_path_walker {
    choice_path_walker(IMixNumber& mix_number);
    uint64_t walk(uint64_t node, size_t choice) const;
private:
    IMixNumber& mix_number_;
};

#define CHOICE_PATH_WALKER_TEMPLATE template<typename IMixNumber>
#define CHOICE_PATH_WALKER choice_path_walker<IMixNumber>

CHOICE_PATH_WALKER_TEMPLATE
CHOICE_PATH_WALKER::choice_path_walker(IMixNumber& mix_number)
    : mix_number_(mix_number) {}

CHOICE_PATH_WALKER_TEMPLATE
uint64_t CHOICE_PATH_WALKER::walk(uint64_t node, size_t choice) const {
    return mix_number_.mix_number(node ^ mix_number_.mix_number(static_cast<uint64_t>(choice) + 1));
}

#undef CHOICE_PATH_WALKER_TEMPLATE
#undef CHOICE_PATH_WALKER

#endif
