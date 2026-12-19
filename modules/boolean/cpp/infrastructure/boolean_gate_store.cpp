#include "infrastructure/boolean_gate_store.hpp"
#include <utility>

boolean_gate_store::boolean_gate_store()
    : gates_() {}

const std::shared_ptr<const function_definition>& boolean_gate_store::get_gate(size_t table) const {
    return gates_.at(table);
}

void boolean_gate_store::set_gate(size_t table, std::shared_ptr<const function_definition> gate) {
    gates_.at(table) = std::move(gate);
}
