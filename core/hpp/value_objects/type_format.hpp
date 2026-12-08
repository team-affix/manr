#ifndef TYPE_FORMAT_HPP
#define TYPE_FORMAT_HPP

#include <any>
#include <functional>
#include <string>

// How a value of one base type is written as text. Made by the domain that defines the type and found only in the
// format table. Equal values print equally, so a printed value also serves as a key. Holds a callable, so it has no
// `operator<=>`.
struct type_format {
    std::function<std::string(const std::any&)> print;
};

#endif
