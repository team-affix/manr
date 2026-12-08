#ifndef NAME_MAKER_HPP
#define NAME_MAKER_HPP

#include <cstddef>
#include <string>

// Makes names for helpers that stay as their own definitions, each one new: `f1`, `f2`, ...
struct name_maker {
    name_maker();
    std::string make_name();
private:
    size_t next_;
};

#endif
