#ifndef CANDIDATE_CHECKER_HPP
#define CANDIDATE_CHECKER_HPP

#include <any>
#include <limits>
#include "value_objects/body_id.hpp"
#include "value_objects/data_set.hpp"
#include "value_objects/node.hpp"

// Checks the rule: a candidate replaces a cut iff it produces, on every row of the cut's data set, the output recorded
// there. The candidate is syntax whose param `i` reads input column `i`; it is run on each row and its result compared
// with the output by the output type's equality.
template<typename IEvaluate, typename IGetType>
struct candidate_checker {
    candidate_checker(IEvaluate& evaluate, IGetType& get_type);
    bool check(const node* candidate, const data_set& data);
private:
    // The candidate is in no pool. It is evaluated by an evaluation that records nothing, so the ID only has to be one
    // no body has.
    static constexpr body_id k_candidate_body = std::numeric_limits<body_id>::max();

    IEvaluate& evaluate_;
    IGetType& get_type_;
};

#define CANDIDATE_CHECKER_TEMPLATE template<typename IEvaluate, typename IGetType>
#define CANDIDATE_CHECKER candidate_checker<IEvaluate, IGetType>

CANDIDATE_CHECKER_TEMPLATE
CANDIDATE_CHECKER::candidate_checker(IEvaluate& evaluate, IGetType& get_type)
    : evaluate_(evaluate)
    , get_type_(get_type) {}

CANDIDATE_CHECKER_TEMPLATE
bool CANDIDATE_CHECKER::check(const node* candidate, const data_set& data) {
    const auto& output_type = get_type_.get(data.output_type);
    for (size_t row = 0; row < data.inputs.size(); ++row) {
        const std::any produced = evaluate_.evaluate(k_candidate_body, candidate, data.inputs[row]);
        if (!output_type.equals(produced, data.outputs[row])) return false;
    }
    return true;
}

#undef CANDIDATE_CHECKER_TEMPLATE
#undef CANDIDATE_CHECKER

#endif
