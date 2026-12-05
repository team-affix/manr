# MANR — project memory for Claude Code

## What this is

MANR is a symbolic expression reduction engine in C++20 for AML (abstractive machine learning): find the smallest
symbolic expression that reproduces a data set.

It is being rebuilt around **semantics-based reduction**; a solver of this class is a **Richter solver**. Read
`docs/semantics-based-reduction.md` before any design work, and `docs/open-questions.md` for what is not decided. In
short:

- **Invariant.** Every search state is a closed expression that fits the data. No free variables, no holes, no
  residual goals. The start state is synthesis on the data at the root, falling back to a lookup table.
- **The one rule.** A term `t` (any term, not necessarily a cut) can replace a cut `j` iff `t ≡ j (mod I_j)`, where
  `I_j` is the set of input tuples seen at `j` while the root is evaluated on the data (under a wiring of `t`'s inputs
  to `j`'s inputs). A cut names positions (child-index paths from the body's root), never nodes, so one occurrence of
  a shared node can be cut alone. A cut's inputs are the edges it severs; every leaf takes all of the context's
  arguments as implicit inputs, so a cut containing a leaf has them all. `t` may ignore inputs; subtrees left unread
  are removed. `t` is checked by evaluating it on demand. Laws within one context are the same rule, holding on every
  input. There are other kinds of rewrite that need no cuts, domain-free (laws that move computation between contexts:
  inlining, floating a `let`) or domain-specific.
- **Extension** (`I_B ⊇ I_A` and equal outputs on `I_A`) implies the rule, is read off the trace with no evaluation,
  and is transitive.
- **Detectors are eager**: they resolve unknowns internally and emit a finished term, or nothing.
- **Objective.** Smallest node count over a fixed set of primitives.
- **Representation.** Syntax and values are separate. A **value** is a C++ payload alone (`std::any`). A type is
  interned: a base type is a C++ type, keyed by `std::type_index`, and a function type is a signature of types, so a
  function value is typed by what it references and no type is recursive. A base type's descriptor, a `type`
  (equality, hash, printer), is found only in the type table. A **node** (syntax) is a **param** (an index into its body's arguments) or a **call** (a pointer to a function
  definition, plus children). A **function definition** is a primitive (name, signature, erased callable) or a body
  (name, signature, a context ID into the pool, which maps it to the body's syntax). Bodies sit in a **flat pool** and
  are **pure**: no captures in syntax; capturing happens at runtime by partial application. Function values are not
  canonical and never compared.
- **Reduction and synthesis are decoupled**: their seam is a small data set (input rows and the outputs they must give).
- **The core is domain-free**: values, definitions, syntax, evaluation and tracing, cuts, the rule, enumeration,
  search. A domain adds primitives, types, laws, synthesizers (above all for constants) and cheap filters.

The earlier syntax-based system (holes `?n`, piecewise catch-alls, binders, modules per domain, solvers, benchmarks)
was removed. Its last state is `d416c62` on `master`.

## Layout

Three layers, each depending only on those above it. Today only `core/` exists; the other two are the layout the repo
grows into.

```
core/hpp/{infrastructure,value_objects}   domain-free: types, definitions, nodes and their pool, the function pool,
core/cpp/...                              node positions and their pool, cuts and their inputs, replacing a cut,
core/test/{unit,integration}              invocations and their registry, and the tracing evaluator; next: seen
                                          inputs, the check. core/test/main.cpp is the GTest entry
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

- Nodes are hash-consed: pointer equality is structural equality. This is for memory only; nothing may rely on
  it. Bodies are not contracted.
- Integers are `integer` (`core/hpp/value_objects/integer.hpp`, Boost's `cpp_int`): exact, never overflows. Don't use
  built-in integer types for literal values.
- **No named variables**: a param is an index into its body's arguments (`0 … n−1`). Don't add a named variable,
  and don't add a free variable.
- **No inheritance** beyond the manifest naming trick, unless the user explicitly approves it.

## Build & test

- `make core_debug_fast && ./build/core_debug_fast`, or `make run_tests`. `--gtest_filter=...` narrows a run.
- `make run_valgrind` runs the tests under Valgrind and fails on any lost block or memory error. Run it after every
  change that touches ownership: node positions and invocations are freed by custom deleters (`new`/`delete`).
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
