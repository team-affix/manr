#include "rules/list_identity_map_remover.hpp"

list_identity_map_remover::list_identity_map_remover(list_symbols symbols)
    : symbols_(symbols) {}

void list_identity_map_remover::detect(const expr* e, std::vector<rewrite>& out) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    const bool map = functor != nullptr && functor->id == symbols_.map && functor->args.size() == 2;
    if (!map)
        return;
    const expr::functor* function = std::get_if<expr::functor>(&functor->args[0]->content);
    const bool lambda = function != nullptr && function->id == symbols_.lambda && function->args.size() == 1;
    if (!lambda)
        return;
    const expr::functor* body = std::get_if<expr::functor>(&function->args[0]->content);
    const bool identity = body != nullptr && body->id == symbols_.element && body->args.empty();
    if (!identity)
        return;
    out.push_back([result = functor->args[1]]() { return result; });
}
