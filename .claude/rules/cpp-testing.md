---
description: Unit vs integration testing — definitions, rules, and how to choose
---

# Testing: Unit vs Integration

**Test code has its own rules**: this file, `cpp-testing-fixtures.md`, `cpp-testing-mocks.md` and
`cpp-testing-policy.md`. The other rules in `.claude/rules/` cover non-test source only and do not apply to tests.

Uses Google Test + Google Mock. For timely local dev prefer the `_fast` debug
variant (e.g. `make core_debug_fast`).

## Layout

- `<package>/test/unit/` — unit tests (one real component per file)
- `<package>/test/integration/` — several real components wired together
- `<package>/test/main.cpp` — GTest entry point for that package's binary

Both directories are flat: one file per component, no subdirectories. Test helpers are few and flat: a fixture
member or a small named struct, and no helper calls another helper.

## Unit tests

Verify ONE class/function (the SUT). The SUT is the only real production type;
every collaborator is a GMock mock passed as a template parameter.

1. Exactly one real implementation (the SUT).
2. Mock every dependency with GMock.
3. Do not wire multiple real infrastructure components — if you need two real
   types together, it belongs in integration.
4. Prefer observable outcomes; use `EXPECT_CALL` for delegation contracts.
   Avoid `Times(0)` on unrelated methods unless the test is about "must not call".
5. Call the concrete SUT directly (`detector.detect()`), not via an alias.

Stack value types (`expr`, `rule`, lineages) are inputs, not collaborators.

Build input expressions as stack `expr` values by default. Reach for a real `expr_pool` only when the behavior under
test depends on interning (pointer identity of equal expressions). Using a pool to build inputs is allowed. Handing
the pool to the SUT as a collaborator (its `IMakeFunctor`) is not: that is two real components, so the test is an
integration test.

## Integration tests

Check behavior that only appears when TWO OR MORE real components work together.

1. Use real implementations for each type in the slice under test.
2. Still mock types OUTSIDE the slice with GMock.
3. Assert end-state / cross-component invariants.
4. Do not duplicate unit coverage.

## Choosing

| Question | Unit | Integration |
|----------|------|-------------|
| Can collaborators be fully specified with `EXPECT_CALL`? | Yes | — |
| Correctness depends on real interning / undo / bind chaining? | — | Yes |
| One class's logic is the focus? | Yes | — |
| A pipeline or factory stack is the focus? | — | Yes |

When in doubt: unit test with mocks first; add integration when mocks would
have to reimplement another component to be meaningful.

## Naming

- Unit: `<package>/test/unit/<component>.cpp` — `ComponentTest`.
- Integration: `<package>/test/integration/<component>.cpp` — `*IntegrationTest`.
- Mock types: `Mock` + capability name (`MockBindMap`, `MockTrail`).
