#include "rules/boolean_law_maker.hpp"

#include <utility>

boolean_law_maker::boolean_law_maker(std::shared_ptr<const function_definition> and_definition,
                                     std::shared_ptr<const function_definition> or_definition,
                                     std::shared_ptr<const function_definition> xor_definition,
                                     std::shared_ptr<const function_definition> not_definition,
                                     std::shared_ptr<const function_definition> true_definition,
                                     std::shared_ptr<const function_definition> false_definition)
    : and_definition_(std::move(and_definition))
    , or_definition_(std::move(or_definition))
    , xor_definition_(std::move(xor_definition))
    , not_definition_(std::move(not_definition))
    , true_definition_(std::move(true_definition))
    , false_definition_(std::move(false_definition)) {}

law_book boolean_law_maker::make_laws() const {
    const term x = make_variable(0);
    const term y = make_variable(1);
    const term z = make_variable(2);
    const term yes = make_call(true_definition_, {});
    const term no = make_call(false_definition_, {});
    law_book laws{.nongrowing = {}, .growing = {}};
    // Each binary law and its mirror, `and` then `or`: the one is the other with the operators and constants swapped.
    for (const bool conjunctive : {true, false}) {
        const std::shared_ptr<const function_definition>& op = conjunctive ? and_definition_ : or_definition_;
        const std::shared_ptr<const function_definition>& dual = conjunctive ? or_definition_ : and_definition_;
        const term& identity = conjunctive ? yes : no;
        const term& annihilator = conjunctive ? no : yes;
        const term not_x = make_call(not_definition_, {x});
        const term not_y = make_call(not_definition_, {y});
        std::vector<law>& nongrowing = laws.nongrowing;
        std::vector<law>& growing = laws.growing;
        // Idempotence.
        nongrowing.push_back(law{.pattern = make_call(op, {x, x}), .rewrite = x});
        growing.push_back(law{.pattern = x, .rewrite = make_call(op, {x, x})});
        // Identity.
        nongrowing.push_back(law{.pattern = make_call(op, {x, identity}), .rewrite = x});
        nongrowing.push_back(law{.pattern = make_call(op, {identity, x}), .rewrite = x});
        growing.push_back(law{.pattern = x, .rewrite = make_call(op, {x, identity})});
        // Annihilation.
        nongrowing.push_back(law{.pattern = make_call(op, {x, annihilator}), .rewrite = annihilator});
        nongrowing.push_back(law{.pattern = make_call(op, {annihilator, x}), .rewrite = annihilator});
        // Complement.
        nongrowing.push_back(law{.pattern = make_call(op, {x, not_x}), .rewrite = annihilator});
        nongrowing.push_back(law{.pattern = make_call(op, {not_x, x}), .rewrite = annihilator});
        // Absorption.
        nongrowing.push_back(law{.pattern = make_call(op, {x, make_call(dual, {x, y})}), .rewrite = x});
        // De Morgan: two negations under `op` are one over its dual.
        nongrowing.push_back(law{.pattern = make_call(op, {not_x, not_y}),
                                 .rewrite = make_call(not_definition_, {make_call(dual, {x, y})})});
        growing.push_back(law{.pattern = make_call(not_definition_, {make_call(dual, {x, y})}),
                              .rewrite = make_call(op, {not_x, not_y})});
        // Factoring, and distribution backwards.
        nongrowing.push_back(law{.pattern = make_call(dual, {make_call(op, {x, y}), make_call(op, {x, z})}),
                                 .rewrite = make_call(op, {x, make_call(dual, {y, z})})});
        growing.push_back(law{.pattern = make_call(op, {x, make_call(dual, {y, z})}),
                              .rewrite = make_call(dual, {make_call(op, {x, y}), make_call(op, {x, z})})});
        // Commutativity and associativity, which keep the size.
        nongrowing.push_back(law{.pattern = make_call(op, {x, y}), .rewrite = make_call(op, {y, x})});
        nongrowing.push_back(law{.pattern = make_call(op, {x, make_call(op, {y, z})}),
                                 .rewrite = make_call(op, {make_call(op, {x, y}), z})});
        nongrowing.push_back(law{.pattern = make_call(op, {make_call(op, {x, y}), z}),
                                 .rewrite = make_call(op, {x, make_call(op, {y, z})})});
    }
    // Double negation.
    laws.nongrowing.push_back(
        law{.pattern = make_call(not_definition_, {make_call(not_definition_, {x})}), .rewrite = x});
    laws.growing.push_back(
        law{.pattern = x, .rewrite = make_call(not_definition_, {make_call(not_definition_, {x})})});
    // Exclusive or.
    {
        const term not_x = make_call(not_definition_, {x});
        const term not_y = make_call(not_definition_, {y});
        const term x_xor_y = make_call(xor_definition_, {x, y});
        const term spelled = make_call(or_definition_, {make_call(and_definition_, {x, not_y}),
                                                        make_call(and_definition_, {not_x, y})});
        const term negation_spelled = make_call(or_definition_, {make_call(and_definition_, {x, y}),
                                                                 make_call(and_definition_, {not_x, not_y})});
        std::vector<law>& nongrowing = laws.nongrowing;
        std::vector<law>& growing = laws.growing;
        // A thing with itself, or with its negation.
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {x, x}), .rewrite = no});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {x, not_x}), .rewrite = yes});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {not_x, x}), .rewrite = yes});
        // Constants.
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {x, no}), .rewrite = x});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {no, x}), .rewrite = x});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {x, yes}), .rewrite = not_x});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {yes, x}), .rewrite = not_x});
        growing.push_back(law{.pattern = x, .rewrite = make_call(xor_definition_, {x, no})});
        // Two negations cancel, and a negation moves inside.
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {not_x, not_y}), .rewrite = x_xor_y});
        growing.push_back(law{.pattern = x_xor_y, .rewrite = make_call(xor_definition_, {not_x, not_y})});
        nongrowing.push_back(law{.pattern = make_call(not_definition_, {x_xor_y}),
                                 .rewrite = make_call(xor_definition_, {not_x, y})});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {not_x, y}),
                                 .rewrite = make_call(not_definition_, {x_xor_y})});
        // Spelled in `and`, `or` and `not`.
        nongrowing.push_back(law{.pattern = spelled, .rewrite = x_xor_y});
        nongrowing.push_back(law{.pattern = negation_spelled, .rewrite = make_call(not_definition_, {x_xor_y})});
        growing.push_back(law{.pattern = x_xor_y, .rewrite = spelled});
        // Commutativity and associativity, which keep the size.
        nongrowing.push_back(law{.pattern = x_xor_y, .rewrite = make_call(xor_definition_, {y, x})});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {x, make_call(xor_definition_, {y, z})}),
                                 .rewrite = make_call(xor_definition_, {x_xor_y, z})});
        nongrowing.push_back(law{.pattern = make_call(xor_definition_, {x_xor_y, z}),
                                 .rewrite = make_call(xor_definition_, {x, make_call(xor_definition_, {y, z})})});
    }
    // Negated constants.
    laws.nongrowing.push_back(law{.pattern = make_call(not_definition_, {yes}), .rewrite = no});
    laws.nongrowing.push_back(law{.pattern = make_call(not_definition_, {no}), .rewrite = yes});
    return laws;
}

term boolean_law_maker::make_variable(size_t index) {
    return term{.content = term::param{.index = index}};
}

term boolean_law_maker::make_call(const std::shared_ptr<const function_definition>& definition,
                                  std::vector<term> children) {
    return term{.content = term::call{.definition = definition, .children = std::move(children)}};
}
