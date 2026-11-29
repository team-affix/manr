#include "infrastructure/list_element_finder.hpp"

#include <variant>

list_element_finder::list_element_finder(list_symbols symbols)
    : symbols_(symbols) {}

std::optional<std::vector<const expr*>> list_element_finder::find_elements(const expr* e) const {
    std::vector<const expr*> elements;
    const expr* rest = e;
    while (true) {
        const expr::functor* functor = std::get_if<expr::functor>(&rest->content);
        if (functor == nullptr)
            return std::nullopt;
        const bool nil = functor->id == symbols_.nil && functor->args.empty();
        if (nil)
            return elements;
        const bool cons = functor->id == symbols_.cons && functor->args.size() == 2;
        if (!cons)
            return std::nullopt;
        elements.push_back(functor->args[0]);
        rest = functor->args[1];
    }
}
