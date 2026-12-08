---
description: Struct and member design conventions for C++ types
---

# Type & Member Design

**Scope: non-test source only** (`core/`, `modules/`, `solvers/` and `bench/`, outside every `test/` directory). Tests
do not follow this rule. They have their own rules: `cpp-testing.md`, `cpp-testing-fixtures.md`, `cpp-testing-mocks.md`
and `cpp-testing-policy.md`.

- Use `struct`, never `class`.
- One outermost type per file (source code). Nested subtypes of that type are
  fine; do not define unrelated types in the same file. The ONLY exception is a
  genuine circular dependency between two types that cannot otherwise be broken —
  then they may share a file.
- No public member variables, EXCEPT value objects (plain data + `operator<=>`).
  Value objects may only have member functions that assist construction.
- No default member initializers. Do NOT set member values in the class/struct
  declaration. Initialize members in the constructor's member initializer list
  when possible, or, as a last-resort fallback, in the constructor body.
- Keep the public surface minimal: only the functions callers actually invoke are
  `public` (alongside the constructor and destructor). Everything else — helpers,
  internal steps, undo/log routines — is `private`. Default to `private` and
  promote a function to `public` only when it is part of the type's API.
- Prefer a single constructor and single destructor. Do not overload them.
- No function overloading. Two functions with distinct purposes get distinct
  names (e.g. `reduce_nullary` / `reduce_unary`, not two `reduce`).
- No default parameters, with one exception: a limit parameter (term caps, candidate counts, degree bounds, step
  budgets) of any type (a rule, a hypothesis source or an infra) takes a default argument, its known reasonable
  value. The constant is named exactly `k_<module>_default_<parameter>` after the parameter it defaults
  (`max_degree = k_arith_default_max_degree`) and lives in that type's header. A caller can still pass any value. A
  `k_<module>_default_*` name is reserved for such defaults: a fixed constant that defaults no parameter is a plain
  `k_` name. Everything else: the caller specifies every argument.
- No optional arguments and no optional template arguments.
- Remove `explicit` on constructors; we don't keep it (it's usually unnecessary).

## Value objects

A type is a **value object** when it is meant to be regularly constructed, copied
and passed around by value, and destroyed, and it exists to carry data rather than
behavior. Value objects are the exception to the member rules above: their data
members are `public`, and they define `operator<=>`. They may only have member
functions that assist their own construction — no injected collaborators, no
lifecycle/orchestration behavior. Behavior types (private state, injected
collaborators, methods that do work) are NOT value objects.

```cpp
// value object: public data is allowed
struct goal_lineage {
    const resolution_lineage* parent;
    subgoal_id idx;
    auto operator<=>(const goal_lineage&) const = default;
};

// behavior type: private state, private helpers, distinct names
struct dbuct_unit_goals {
    void push(const goal_lineage* gl);
    std::optional<const goal_lineage*> pop();
private:
    void log(unit_goals_action action);
    void undo_action(const unit_goals_action& action);
    vec_t queue_;
};
```

## Manifests are value objects

A manifest (`<name>_manifest`, `<name>_rules_manifest`, a kernel manifest) is the composition root. It is NOT
infrastructure: all it does is hold its constituents. So it is a value object with two exceptions to the shape
above: it is never compared (no `operator<=>`) and it owns its constituents by value.

- Every constituent is a public member, declared in dependency order.
- Its only function is its constructor. No member functions, static or not: interning, parsing, converting or
  naming anything is the job of a constituent (an infra) that the constructor's init list calls.
- Its nested types are the naming trick only: `struct x_t : y<...> { using y<...>::y; };`.

```cpp
// BAD: a manifest with a helper
struct list_fit_rules_manifest {
    ...
private:
    static std::vector<uint32_t> intern_placeholders(kernel_t& kernel);
};

// GOOD: a constituent does it, in the init list
struct list_fit_rules_manifest {
    ...
    numbered_symbol_interner_t interner_;
    std::vector<uint32_t> placeholders_;   // , placeholders_(interner_.intern_numbered("hole_", 8))
};
```

## Runtimes are facades

A runtime (`<name>_runtime`) is neither infrastructure nor a value object. It is the non-templated facade a caller
drives: it may expose several public functions (`next()`, `best()`, `derivation()`, …) and it has NO public member
variables. It owns its manifest privately and does no domain work itself: each function delegates to the
manifest's constituents. Manifests are value objects and live in `value_objects/`; runtimes live in their own folder,
`hpp/runtime/` and `cpp/runtime/` (in the core, a module or a solver).

## Member initialization

```cpp
// BAD: default member initializers in the declaration
struct dbuct_frame_bump_allocator {
    uint32_t next_frame_offset_ = 0;
    std::stack<frame> frame_stack_{std::deque<frame>{frame{}}};
};

// GOOD: initialize in the constructor's member initializer list
struct dbuct_frame_bump_allocator {
    dbuct_frame_bump_allocator();
private:
    uint32_t next_frame_offset_;
    std::stack<frame> frame_stack_;
};

dbuct_frame_bump_allocator::dbuct_frame_bump_allocator()
    : next_frame_offset_(0)
    , frame_stack_(std::deque<frame>{frame{}}) {}
```
