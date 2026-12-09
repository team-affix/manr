#ifndef DEFAULT_INVERSE_SYNTHESIZER_HPP
#define DEFAULT_INVERSE_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The steps one inverse may take, unless the caller says otherwise.
inline constexpr size_t k_default_default_inverse_steps = 1000;

// Proposes outer(inner) for a unary outer definition with a known inverse: each row's output is mapped back through the
// inverse, the inner synthesizers fit the rows that gives, and the outer call is put around the smallest inner
// candidate. reverse(map(f, xs)) is found this way, since reverse is its own inverse. The domains give the pairs.
template<typename ICollectCandidates, typename IReadTerm, typename IWriteTerm, typename IMakeDefinition>
struct default_inverse_synthesizer {
    using pair_t = std::pair<std::shared_ptr<const function_definition>, std::shared_ptr<const function_definition>>;

    default_inverse_synthesizer(ICollectCandidates& collect_candidates, IReadTerm& read_term, IWriteTerm& write_term,
                        IMakeDefinition& make_definition, std::vector<pair_t> inverses,
                        size_t steps_per_call = k_default_default_inverse_steps);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ICollectCandidates& collect_candidates_;
    IReadTerm& read_term_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    std::vector<pair_t> inverses_;
    size_t steps_per_call_;
};

#define DEFAULT_INVERSE_SYNTHESIZER_TEMPLATE                                                                           \
    template<typename ICollectCandidates, typename IReadTerm, typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_INVERSE_SYNTHESIZER                                                                                    \
    default_inverse_synthesizer<ICollectCandidates, IReadTerm, IWriteTerm, IMakeDefinition>

DEFAULT_INVERSE_SYNTHESIZER_TEMPLATE
DEFAULT_INVERSE_SYNTHESIZER::default_inverse_synthesizer(ICollectCandidates& collect_candidates, IReadTerm& read_term,
                                         IWriteTerm& write_term, IMakeDefinition& make_definition,
                                         std::vector<pair_t> inverses, size_t steps_per_call)
    : collect_candidates_(collect_candidates)
    , read_term_(read_term)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , inverses_(std::move(inverses))
    , steps_per_call_(steps_per_call) {}

DEFAULT_INVERSE_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_INVERSE_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                           const std::vector<example>& rows) const {
    std::shared_ptr<const function_definition> best;
    size_t best_size = 0;
    for (const pair_t& inverse : inverses_) {
        const function_signature& outer = std::get<function_signature>(inverse.first->function_type->content);
        if (outer.return_type != signature.return_type) continue;
        const type* const inner_type = outer.parameter_types.front();
        std::vector<example> inner_rows;
        try {
            for (const example& row : rows) {
                record scratch{.output = {}, .steps = 0, .evaluations = {}};
                size_t remaining_steps = steps_per_call_;
                inner_rows.push_back(example{.inputs = row.inputs,
                                             .output = inverse.second->callable(scratch, remaining_steps,
                                                                                &row.output)});
            }
        } catch (const evaluation_failure&) {
            continue;
        }
        const function_signature inner_signature{.parameter_types = signature.parameter_types,
                                                 .return_type = inner_type};
        for (const std::shared_ptr<const function_definition>& inner :
             collect_candidates_.collect_candidates(inner_signature, inner_rows)) {
            const size_t size = inner->expression->nodes.size() + 1;
            if (best != nullptr && best_size <= size) continue;
            const term built{.content = term::call{.definition = inverse.first,
                                                   .children = {read_term_.read_term(*inner->expression)}}};
            best = make_definition_.make_definition("inverted",
                                                    write_term_.write_term(signature.parameter_types, built));
            best_size = size;
        }
    }
    return best;
}

#undef DEFAULT_INVERSE_SYNTHESIZER_TEMPLATE
#undef DEFAULT_INVERSE_SYNTHESIZER

#endif
