#include "infrastructure/list_splitter.hpp"

#include "value_objects/integer_list.hpp"

std::optional<recursion_value_split> list_splitter::split_value(const std::any& split) const {
    const integer_list& list = std::any_cast<const integer_list&>(split);
    if (list.empty()) return std::nullopt;
    return recursion_value_split{.fields = {std::any(list.front())},
                       .children = {std::any(integer_list(list.begin() + 1, list.end()))}};
}
