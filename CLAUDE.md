# MANR — project memory for Claude Code

## What this is

MANR is a symbolic expression reduction engine in C++20 for AML (abstractive machine learning): find the smallest
symbolic expression that reproduces a data set.

It is being rebuilt around **semantics-based reduction**; a solver of this class is a **Richter solver**. Read
`docs/semantics-based-reduction.md` before any design work, and `docs/open-questions.md` for what is not decided. In
short:

- **Invariant.** Every search state is a closed expression that fits the data. No free variables, no holes, no
  residual goals. The start state is synthesis on the data at the root, falling back to a lookup table.
- **The one rule.** A candidate `t`, a function definition, can replace a cut `j` iff `t ≡ j (mod I_j)`, where `I_j`
  is the set of input tuples seen at `j` while the root is evaluated on the data. A cut names nodes by ID (its root
  and its frontier); a body is a tree, so the same subterm twice is two nodes. A cut's inputs are the edges it severs;
  every leaf takes all of the context's arguments as implicit inputs, so a cut containing a leaf has them all. `t`
  takes them in order and may ignore some. `t` is checked by calling it on every row, into scratch; writing then
  swaps the cut for one call to `t` with no evaluation, and inlining the call (a law) leaves `t`'s syntax in place.
  Laws within one context are the same rule, holding on every input. Laws that move computation between contexts
  (inlining a call, extracting a cut) need no cuts and no check.
- **Extension** (`I_B ⊇ I_A` and equal outputs on `I_A`) implies the rule, is read off the trace with no evaluation,
  and is transitive.
- **Detectors are eager**: they resolve unknowns internally and emit a finished term, or nothing.
- **Objective.** Smallest node count over a fixed set of primitives.
- **Representation.** Syntax and values are separate. A **value** is a C++ payload alone (`std::any`), cheap to copy.
  A type is interned: a base type is a C++ type, keyed by `std::type_index`, and a function type is a signature of
  types, so no type is recursive. A base type's equality is found only in the equality table. A **node** is a
  **param** (an index into its expression's arguments), a **call** (a definition, plus children) or a **reference** (a
  definition as a function value); every node has a globally unique ID, never reused. A **function definition** is a
  name, a function type, an erased callable and, unless it is a primitive, the **expression** that defines it; it runs
  the same way either way. An **expression** is one function's syntax (parameter types, a tree of nodes; a parent is
  found, not stored); its address is its identity, it is **pure** (capturing happens at runtime by partial
  application), and no expression reaches itself. Function values are not canonical and never compared.
- **Trace.** Running an expression makes an **evaluation**: one **record** per node (output, the steps charged at
  that node, the evaluations made there, which it owns). The **trace** is the record of the model's call on each
  example, and the budget each has. A **step** is one call of a definition; totals and **slack** are counted, never
  stored. An expression's evaluations are found by walking the trace. Prospective work never writes: what it makes is
  owned by whoever holds it, and is dropped or moved into the trace.
- **Reduction and synthesis are decoupled**: their seam is a small data set (input rows and the outputs they must give).
- **The core is domain-free**: types, definitions, syntax, evaluation and the trace, the step budget, cuts, the rule,
  the laws between contexts; later enumeration and search. A domain adds primitives, types, laws, synthesizers
  (above all for constants) and cheap filters.

The earlier syntax-based system (holes `?n`, piecewise catch-alls, binders, modules per domain, solvers, benchmarks)
was removed. Its last state is `d416c62` on `master`.

## Layout

Three layers, each depending only on those above it. Today only `core/` exists; the other two are the layout the repo
grows into.

```
core/hpp/{infrastructure,value_objects}   domain-free: types, definitions, expressions, evaluations, the trace,
core/cpp/...                              the tracing evaluator, tracing a model, reading a cut, fitting a candidate
core/test/{unit,integration}              and writing a replacement, inlining a call, extracting a cut; next: the
                                          search. core/test/main.cpp is the GTest entry
modules/<domain>/                         ONE DOMAIN each; every file carries the domain's prefix
  hpp/value_objects/                      vocabulary (<prefix>_symbols) and the domain's values
  hpp/rules/                              laws and detectors, one per file
  hpp/synthesizers/                       terms proposed from a cut's seen inputs and outputs, one per file
  hpp/infrastructure/                     what they use: evaluators, solvers, canonicalizers
  cpp/, test/{unit,integration}/
solvers/<solver>/                         COMPOSITION only
  hpp/value_objects/                      manifests (value objects: public constituents, a constructor)
  hpp/runtime/                            runtimes (facades a caller drives)
googletest/                               git submodule, not ours to edit
multiprecision/ boost_config/             git submodules: header-only Boost.Multiprecision, standalone
debug_assert.hpp                          DEBUG_ASSERT(cond): throws std::logic_error under -DDEBUG
docs/                                     design notes
```

The shapes inside `rules/` and `synthesizers/` (their one public function) are not fixed yet; decide them with the
first domain.

- `expression`, `evaluation` and `record` are plain value objects: no stored links (a parent, an owner, a total) that
  could fall out of step; what can be found is found. Expressions are not contracted.
- Every integration test ends by comparing the kept trace with a fresh evaluation (`expect_trace_is_fresh`): keep
  that for anything that writes.
- Integers are `integer` (`core/hpp/value_objects/integer.hpp`, Boost's `cpp_int`): exact, never overflows. Don't use
  built-in integer types for literal values.
- **No named variables**: a param is an index into its expression's arguments (`0 … n−1`). Don't add a named variable,
  and don't add a free variable.
- **No inheritance** beyond the manifest naming trick, unless the user explicitly approves it.

## Build & test

- `make core_debug_fast && ./build/core_debug_fast`, or `make run_tests`. `--gtest_filter=...` narrows a run.
- `make run_valgrind` runs the tests under Valgrind and fails on any lost block or memory error. Run it after every
  change that touches ownership.
- The makefile `find`s every `.cpp` under `core/`: a new file is picked up automatically. The first module brings
  back the modules library, its test binary and include-path discovery (`modules/*/hpp`, `solvers/*/hpp`), so later
  modules need no registering.
- There is no regression gate yet; one comes back with the first domain.

## Code style

The rules live in `.claude/rules/*.md` and load automatically. Some of their examples name types of the removed system;
the rules still hold. Core of it: simplest thing that works. `struct` only. Each infra has one job: an active infra is
the doer of one verb with that verb as its only public function, a passive infra is a simple store
(`.claude/rules/cpp-infra-roles.md`). Collaborators are injected by reference as template params named per invoked
capability. No free functions (only `main`). No lambdas or `std::function` (except deferred thunks and GMock actions),
no overloads, no default args (except limit parameters, `k_<module>_default_<parameter>`), no default member
initializers. Paired operations are mirror images. No single-letter names except `e`, the expression a component is
handed.

Conventions:
- Out-of-line template definitions use a `#define X_TEMPLATE` / `#define X` macro pair, `#undef`'d at the end.
- Comma-first constructor init lists. `std::optional` read with `.has_value()` / `.value()`. Locals `const`.
- Value objects use `auto operator<=>(const T&) const = default;` and are built with designated initializers.
- Tests: mocks and the `<Component>Test` fixture in an anonymous namespace; behavior-sentence test names.

## Working agreements

- New public behavior needs a unit test (one real SUT, everything else mocked), or an integration test when
  correctness depends on real interning.
- When asked only to write tests, don't touch non-test source. Never weaken a test to make it pass.
- Be terse. Commit messages short, lowercase, past tense. Branches `feature/`, `enhancement/`, `bug-fix/`.
