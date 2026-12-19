#ifndef BOOLEAN_GATE_STORE_HPP
#define BOOLEAN_GATE_STORE_HPP

#include <array>
#include <cstddef>
#include <memory>
#include "value_objects/function_definition.hpp"

// The definitions of two-input gates made so far, one per truth table: bit `v` of a table is the gate's output when
// its first input is bit 0 of `v` and its second bit 1. Null for a table no gate has yet.
struct boolean_gate_store {
    boolean_gate_store();
    const std::shared_ptr<const function_definition>& get_gate(size_t table) const;
    void set_gate(size_t table, std::shared_ptr<const function_definition> gate);
private:
    std::array<std::shared_ptr<const function_definition>, 16> gates_;
};

#endif
