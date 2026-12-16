#ifndef BOOLEAN_LAW_MAKER_HPP
#define BOOLEAN_LAW_MAKER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/law.hpp"
#include "value_objects/law_book.hpp"
#include "value_objects/term.hpp"

// Makes the laws of Boolean algebra over `and`, `or`, `xor`, `not`, `true` and `false`. Those that never grow: double
// negation, idempotence, identity, annihilation, complement, negated constants, absorption, De Morgan towards one
// negation, factoring, and commutativity and associativity, which keep the size; for `xor`, a thing with itself or its
// negation, a constant, two negations, a negation moved inside, and its spelling in `and`, `or` and `not` (and that of
// its negation) folded into it. Those that grow: double negation, idempotence and identity backwards, De Morgan
// towards two negations, distribution, and `xor` spelled out, given two negations, or added with `false`.
struct boolean_law_maker {
    boolean_law_maker(std::shared_ptr<const function_definition> and_definition,
                      std::shared_ptr<const function_definition> or_definition,
                      std::shared_ptr<const function_definition> xor_definition,
                      std::shared_ptr<const function_definition> not_definition,
                      std::shared_ptr<const function_definition> true_definition,
                      std::shared_ptr<const function_definition> false_definition);
    law_book make_laws() const;
private:
    static term make_variable(size_t index);
    static term make_call(const std::shared_ptr<const function_definition>& definition, std::vector<term> children);

    std::shared_ptr<const function_definition> and_definition_;
    std::shared_ptr<const function_definition> or_definition_;
    std::shared_ptr<const function_definition> xor_definition_;
    std::shared_ptr<const function_definition> not_definition_;
    std::shared_ptr<const function_definition> true_definition_;
    std::shared_ptr<const function_definition> false_definition_;
};

#endif
