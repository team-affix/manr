#ifndef LOGIC_CONNECTIVE_EVALUATOR_HPP
#define LOGIC_CONNECTIVE_EVALUATOR_HPP

#include <cstdint>
#include <vector>
#include "value_objects/logic_symbols.hpp"

// The truth value of a connective or primitive of `logic_symbols` applied to its operands' truth values, in order:
// `not` of one, `and`, `or`, `xor`, `xnor`, `nand`, `nor`, `imp` of two, and `maj`, `mux` of three. The operands must
// match the connective's arity.
struct logic_connective_evaluator {
    logic_connective_evaluator(logic_symbols symbols);
    bool evaluate_connective(uint32_t id, const std::vector<bool>& operands) const;
private:
    logic_symbols symbols_;
};

#endif
