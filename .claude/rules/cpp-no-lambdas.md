---
description: Ban std::function and lambdas except rewrite thunks and a genuinely generic std::visit
---

# No std::function / Lambdas

**Scope: non-test source only** (`core/`, `modules/`, `solvers/` and `bench/`, outside every `test/` directory). Tests
do not follow this rule. They have their own rules: `cpp-testing.md`, `cpp-testing-fixtures.md`, `cpp-testing-mocks.md`
and `cpp-testing-policy.md`.

Never use `std::function` or lambdas when it can be avoided, except as below. Prefer named
functions, template parameters, and injected collaborators.

## Allowed exceptions

A rewrite thunk (`rewrite`, `core/hpp/value_objects/rewrite.hpp`): a rule's detection returns lambdas that capture
what detection found and perform the rewrite when invoked. Deferring work is the point, so a lambda is the right tool.

A `std::visit()` visitor, under the condition below.

### `std::visit`

A `std::visit()` whose visitor is ACTUALLY GENERIC — it treats every
alternative uniformly and does not need to know the concrete argument type.

```cpp
// OK: visitor is generic, same body for every alternative
std::visit([](const auto& node) { node.render(out); }, variant_);
```

Forbidden: a `std::visit()` whose visitor immediately re-splits on the type
(via `if constexpr`, `std::get_if`, overload sets, type traits, etc.). If you
need per-type behavior, that invalidates the visitor use case — dispatch some
other way instead.

```cpp
// BAD: "generic" visitor that just branches on the type again
std::visit([](const auto& n) {
    if constexpr (std::is_same_v<decltype(n), const Leaf&>) { ... }
    else { ... }
}, variant_);
```
