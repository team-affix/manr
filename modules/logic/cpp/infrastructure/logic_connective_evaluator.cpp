#include "infrastructure/logic_connective_evaluator.hpp"

logic_connective_evaluator::logic_connective_evaluator(logic_symbols symbols)
    : symbols_(symbols) {}

bool logic_connective_evaluator::evaluate_connective(uint32_t id, const std::vector<bool>& operands) const {
    if (id == symbols_.negation)
        return !operands[0];
    if (id == symbols_.multiplexer)
        return operands[0] ? operands[1] : operands[2];
    if (id == symbols_.majority)
        return (operands[0] ? 1 : 0) + (operands[1] ? 1 : 0) + (operands[2] ? 1 : 0) >= 2;
    const bool left = operands[0];
    const bool right = operands[1];
    if (id == symbols_.conjunction)
        return left && right;
    if (id == symbols_.disjunction)
        return left || right;
    if (id == symbols_.exclusion)
        return left != right;
    if (id == symbols_.equivalence)
        return left == right;
    if (id == symbols_.alternative_denial)
        return !(left && right);
    if (id == symbols_.joint_denial)
        return !(left || right);
    return !left || right;
}
