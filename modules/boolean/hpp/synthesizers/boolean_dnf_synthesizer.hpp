#ifndef BOOLEAN_DNF_SYNTHESIZER_HPP
#define BOOLEAN_DNF_SYNTHESIZER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// Proposes an `or` of `and`s of input bits, some negated, that fits every row: always at least one, so it can start
// any search. Each term starts as one row that must be covered, every input a literal, and drops each literal it can
// while it still matches no row of the other output; a row a term already covers starts none. Unseen inputs are
// free, so a term widens over them as far as the rows allow. It proposes two covers, which differ on unseen inputs:
// one of the rows giving true, then the negated cover of the rows giving false. Rows of one output alone (or none)
// give that constant (false for none) and nothing else.
template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
struct boolean_dnf_synthesizer {
    boolean_dnf_synthesizer(IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                            std::shared_ptr<const function_definition> and_definition,
                            std::shared_ptr<const function_definition> or_definition,
                            std::shared_ptr<const function_definition> not_definition,
                            std::shared_ptr<const function_definition> true_definition,
                            std::shared_ptr<const function_definition> false_definition);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    // A literal per input: nothing when the input was dropped, else the bit the input must have.
    using cube_t = std::vector<std::optional<bool>>;

    bool match_cube(const cube_t& cube, const std::vector<bool>& inputs) const;
    term make_cube_term(const cube_t& cube) const;
    term make_cover(const std::vector<const std::vector<bool>*>& covered,
                    const std::vector<const std::vector<bool>*>& avoided, bool negated) const;
    term make_call(const std::shared_ptr<const function_definition>& definition, std::vector<term> children) const;

    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    std::shared_ptr<const function_definition> and_definition_;
    std::shared_ptr<const function_definition> or_definition_;
    std::shared_ptr<const function_definition> not_definition_;
    std::shared_ptr<const function_definition> true_definition_;
    std::shared_ptr<const function_definition> false_definition_;
};

#define BOOLEAN_DNF_SYNTHESIZER_TEMPLATE template<typename IWriteTerms, typename IMakeDefinition, typename IMakeName>
#define BOOLEAN_DNF_SYNTHESIZER boolean_dnf_synthesizer<IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
BOOLEAN_DNF_SYNTHESIZER::boolean_dnf_synthesizer(IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                                 IMakeName& make_name,
                                                 std::shared_ptr<const function_definition> and_definition,
                                                 std::shared_ptr<const function_definition> or_definition,
                                                 std::shared_ptr<const function_definition> not_definition,
                                                 std::shared_ptr<const function_definition> true_definition,
                                                 std::shared_ptr<const function_definition> false_definition)
    : write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , and_definition_(std::move(and_definition))
    , or_definition_(std::move(or_definition))
    , not_definition_(std::move(not_definition))
    , true_definition_(std::move(true_definition))
    , false_definition_(std::move(false_definition)) {}

BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_DNF_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    std::vector<const std::vector<bool>*> ones;
    std::vector<const std::vector<bool>*> zeros;
    for (const example& row : rows)
        (row.output ? ones : zeros).push_back(&row.inputs);
    std::vector<term> covers;
    const bool constant = ones.empty() || zeros.empty();
    if (constant) covers.push_back(make_call(ones.empty() ? false_definition_ : true_definition_, {}));
    else covers = {make_cover(ones, zeros, false), make_cover(zeros, ones, true)};
    std::vector<std::shared_ptr<const function_definition>> proposed;
    for (const term& cover : covers)
        proposed.push_back(make_definition_.make_definition(
            make_name_.make_name(), write_terms_.write_terms(signature.parameter_count, {cover})));
    return proposed;
}

// The `or` of cubes that covers every `covered` row and matches no `avoided` one, negated if asked. Both must hold
// rows.
BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
term BOOLEAN_DNF_SYNTHESIZER::make_cover(const std::vector<const std::vector<bool>*>& covered,
                                         const std::vector<const std::vector<bool>*>& avoided, bool negated) const {
    std::vector<cube_t> cubes;
    for (const std::vector<bool>* const row : covered) {
        bool covered_already = false;
        for (const cube_t& cube : cubes)
            covered_already = covered_already || match_cube(cube, *row);
        if (covered_already) continue;
        cube_t cube(row->begin(), row->end());
        for (size_t dropped = 0; dropped < cube.size(); ++dropped) {
            const std::optional<bool> kept = cube[dropped];
            cube[dropped] = std::nullopt;
            bool matches_avoided = false;
            for (const std::vector<bool>* const other : avoided)
                matches_avoided = matches_avoided || match_cube(cube, *other);
            if (matches_avoided) cube[dropped] = kept;
        }
        cubes.push_back(std::move(cube));
    }
    std::optional<term> cover;
    for (const cube_t& cube : cubes)
        cover = cover.has_value() ? make_call(or_definition_, {std::move(cover.value()), make_cube_term(cube)})
                                  : make_cube_term(cube);
    if (!negated) return std::move(cover.value());
    return make_call(not_definition_, {std::move(cover.value())});
}

// Whether every literal of a cube holds of some inputs.
BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
bool BOOLEAN_DNF_SYNTHESIZER::match_cube(const cube_t& cube, const std::vector<bool>& inputs) const {
    for (size_t index = 0; index < cube.size(); ++index)
        if (cube[index].has_value() && cube[index].value() != inputs[index]) return false;
    return true;
}

// The `and` of a cube's literals, `true` when it has none.
BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
term BOOLEAN_DNF_SYNTHESIZER::make_cube_term(const cube_t& cube) const {
    std::optional<term> conjunction;
    for (size_t index = 0; index < cube.size(); ++index) {
        if (!cube[index].has_value()) continue;
        term literal{.content = term::param{.index = index}};
        if (!cube[index].value()) literal = make_call(not_definition_, {std::move(literal)});
        conjunction = conjunction.has_value()
                          ? make_call(and_definition_, {std::move(conjunction.value()), std::move(literal)})
                          : std::move(literal);
    }
    if (!conjunction.has_value()) return make_call(true_definition_, {});
    return std::move(conjunction.value());
}

BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
term BOOLEAN_DNF_SYNTHESIZER::make_call(const std::shared_ptr<const function_definition>& definition,
                                        std::vector<term> children) const {
    return term{.content = term::call{.definition = definition, .children = std::move(children)}};
}

#undef BOOLEAN_DNF_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_DNF_SYNTHESIZER

#endif
