#include "infrastructure/loop_splitter.hpp"

#include "value_objects/integer.hpp"

std::optional<recursion_value_split> loop_splitter::split_value(const std::any& split) const {
    const integer& count = std::any_cast<const integer&>(split);
    if (count <= 0) return std::nullopt;
    return recursion_value_split{.fields = {std::any(count)}, .children = {std::any(integer(count - 1))}};
}
