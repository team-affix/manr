#include "infrastructure/list_printer.hpp"

#include "value_objects/integer_list.hpp"

std::string list_printer::operator()(const std::any& printed) const {
    std::string text = "[";
    for (const integer& element : std::any_cast<const integer_list&>(printed))
        text += (text.size() == 1 ? "" : ", ") + element.str();
    return text + "]";
}
