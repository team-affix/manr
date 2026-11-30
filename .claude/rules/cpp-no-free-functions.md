---
description: Ban namespace-scope functions; shared logic becomes an injected doer
---

# No Free Functions

**Scope: non-test source only** (`core/`, `modules/`, `solvers/` and `bench/`, outside every `test/` directory). Tests
do not follow this rule. They have their own rules: `cpp-testing.md`, `cpp-testing-fixtures.md`, `cpp-testing-mocks.md`
and `cpp-testing-policy.md`.

Every function is a member of a type. Never define a function at namespace or global scope: not an `inline` helper
in a header, not a `static` or anonymous-namespace helper in a `.cpp`, not a template function.

The only exception is `main`.

## Where the logic goes instead

- A step only one type needs is a private member of that type. It may be `static` when it needs no state.
- Logic two or more types need is its own active infra (one doer, one verb), injected into each user as a template
  parameter. Never copy a helper, static or not, into a second type.

```cpp
// BAD: a free helper shared by two rules
inline bool holds_hole(const expr* e) { ... }

// BAD: the same private static helper copied into several types
struct poly_hole_binder { private: static bool holds_hole(const expr* e); };
struct poly_atom_unifier { private: static bool holds_hole(const expr* e); };

// GOOD: one doer, injected where it is needed
struct hole_finder {
    const expr::var* find_hole(const expr* e) const;
};

template<typename IFindHole, ...>
struct poly_hole_binder {
private:
    IFindHole& find_hole_;
};
```

## Scope

These rules apply to all non-test source in `core/`, `modules/`, `solvers/` and `bench/`. Bench programs are held to
them as non-test source. Test code is not: it follows the testing rules only.
