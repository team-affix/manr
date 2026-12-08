#include "infrastructure/name_maker.hpp"

name_maker::name_maker()
    : next_(1) {}

std::string name_maker::make_name() {
    return "f" + std::to_string(next_++);
}
