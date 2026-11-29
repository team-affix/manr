#ifndef LIST_MAKER_HPP
#define LIST_MAKER_HPP

#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/list_symbols.hpp"

// Interns a list value as `cons(e1, cons(e2, ... nil))`.
template<typename IMakeFunctor>
struct list_maker {
    list_maker(IMakeFunctor& make_functor, list_symbols symbols);
    const expr* make_list(const std::vector<const expr*>& elements);
private:
    IMakeFunctor& make_functor_;
    list_symbols symbols_;
};

#define LIST_MAKER_TEMPLATE template<typename IMakeFunctor>
#define LIST_MAKER          list_maker<IMakeFunctor>

LIST_MAKER_TEMPLATE LIST_MAKER::list_maker(IMakeFunctor& make_functor, list_symbols symbols)
    : make_functor_(make_functor)
    , symbols_(symbols) {}

LIST_MAKER_TEMPLATE const expr* LIST_MAKER::make_list(const std::vector<const expr*>& elements) {
    const expr* list = make_functor_.make_functor(symbols_.nil, {});
    for (auto element = elements.rbegin(); element != elements.rend(); ++element)
        list = make_functor_.make_functor(symbols_.cons, {*element, list});
    return list;
}

#undef LIST_MAKER
#undef LIST_MAKER_TEMPLATE

#endif
