# MANR — project memory for Claude Code

## What this is

MANR is a symbolic expression reduction engine in C++20 for AML (abstractive machine learning): find the smallest
symbolic expression that reproduces a data set.

It is being rebuilt around **semantics-based reduction**; a solver of this class is a **Richter solver**. Read
`docs/semantics-based-reduction.md` before any design work, and `docs/open-questions.md` for what is not decided. In
short:

- **The big idea: cut replacement.** Reduction is local semantic equivalence. Any fragment of the model (a cut) may
  be swapped for any term that agrees with it on the inputs that fragment actually sees, and nowhere else. So the
  problem decomposes: the start state is synthesis on the data, by the injected synthesizers; with a lookup among
  them it can be the lookup piecewise, each arm a helper that sees only its own rows. A cut of the whole piecewise is
  root synthesis, a cut of one arm is synthesis on a subset of the data, and a cut inside a helper is a cut of that
  helper's syntax. The search makes three kinds of move: cut replacement (a candidate, then inlining its call), laws
  (inlining a helper's call is a rare growing one, so helpers stay for reuse), and helper moves: creating a helper
  that two cuts share (a drawn cut's partner is the first entry, a recent cut with one of up to 100 distinct
  wirings of its inputs, kept newest first in a bounded deque per arity, left after the drawn cut's seen rows filter
  the entries one row at a time), or reusing the model's helpers on cuts drawn from anywhere. A cut is never extracted alone into a one-caller helper.
- **Invariant.** Every search state is a closed expression that fits the data. No free variables, no holes, no
  residual goals. The start state is the smallest model the injected synthesizers fit on the data alone, reduced;
  there is no separate start path (a lookup is one synthesizer, in the default module).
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
  example, and the budget each has. A **step** is one call of a definition. For speed, the trace keeps each example's
  step total (slack is the budget less it) and each evaluation lists which of its records own evaluations, so an
  expression's evaluations are found by walking only those; every writer keeps both, and the integration tests check
  them against a fresh evaluation. Prospective work never writes: what it makes is owned by whoever holds it, and is
  dropped or moved into the trace.
- **Reach.** The `reach_store` lists every node the model reaches (its own and its helpers') with its parent, every
  call of a helper, and how many calls reach each expression. Each listed node also has a heat (1 to 64) that weighs
  how likely it is to root a cut: a node is listed cold, a write warms it and six levels above it, and a cut kept as
  it is halves its root's heat. The syntax writers keep it, indexing what they put in before unindexing
  what they take out, so no move walks the model: size, helpers, gain, cut roots, law places and inlined calls are all
  read or drawn from it.
- **Reduction and synthesis are decoupled**: their seam is a small data set (input rows and the outputs they must give).
- **The core is domain-free, and it holds no synthesizer**: the representation of types and definitions (it predefines
  none), syntax, evaluation and the trace, the step budget, cuts, the rule, the laws between contexts, the search.
  Every synthesizer, primitive and type comes from a module. A module adds primitives, types, laws, synthesizers and
  cheap filters. Changing the core is a last resort: that new problems are solved by modules alone, the core
  unchanged, is the evidence the foundation is sound.
- **Synthesizers take only data.** A synthesis call's arguments are a signature and rows, never syntax of the model
  or of the cut it may replace; a synthesizer may read syntax only of what its own nested synthesis calls return.
  Whatever needs the model's syntax is a law.

The earlier syntax-based system (holes `?n`, piecewise catch-alls, binders, modules per domain, solvers, benchmarks)
was removed. Its last state is `d416c62` on `master`.

## Layout

Three layers, each depending only on those above it. The modules are `default` (the vocabulary and synthesizers
nearly every problem uses), `recursion` (folds, histories, pairs and loops fitted from data), and the domains
`integer`, `boolean`, `list`, `tree`, `loop` and `text`; the one solver is `solvers/richter/`, with a greedy
(best-improvement), an eager (first-improvement) and a core runtime (simple synthesizers only, no domain composers).

```
core/hpp/{infrastructure,value_objects}   domain-free, no synthesizers: types, definitions, expressions,
core/cpp/...                              evaluations, the trace, reading a cut, fitting a candidate, writing a
core/test/{unit,integration}              replacement, inlining a call, extracting a cut; the gain, the step
                                          finder, the reducer, the model solver and the collectors.
                                          core/test/main.cpp is the GTest entry
modules/default/                          literals, case, partial application, the term enumerator and its bank
                                          cache; the lookup, constant, projection, enumerating, piecewise,
                                          decomposing and inverse synthesizers; the case rewriter (a law)
modules/recursion/                        the recursion, history, pair and loop synthesizers
modules/<domain>/                         ONE DOMAIN each; every file carries the domain's prefix
  hpp/value_objects/                      the domain's values
  hpp/rules/                              laws, one per file
  hpp/synthesizers/                       terms proposed from a cut's seen inputs and outputs, one per file
  hpp/infrastructure/                     callables, equality, format, and what synthesizers use
  cpp/, test/{unit,integration}/
modules/test/main.cpp                     the GTest entry of every domain's tests
solvers/<solver>/                         COMPOSITION only
  hpp/value_objects/                      manifests (value objects: public constituents, a constructor)
  hpp/runtime/                            runtimes (facades a caller drives)
  hpp/infrastructure/                     choosers: which constituent a manifest wires, stateless
  cpp/, test/{unit,integration,benchmark}/
solvers/test/main.cpp                     the GTest entry of every solver's tests
googletest/                               git submodule, not ours to edit
multiprecision/ boost_config/             git submodules: header-only Boost.Multiprecision, standalone
debug_assert.hpp                          DEBUG_ASSERT(cond): throws std::logic_error under -DDEBUG
docs/                                     design notes
```

A synthesizer's one public function is `synthesize(signature, rows)`: a function definition with an expression (so its
call can be inlined), or null. The search's strategy is the injected stopper (`eager_stopper`, `exhaustive_stopper`).

- `expression` and `record` are plain value objects: no stored links (a parent, an owner, a total) that could fall
  out of step; what can be found is found. The exceptions, kept for speed, are an evaluation's owner list, the trace's
  per-example step totals and the reach store (above). Expressions are not contracted.
- Every integration test ends by comparing the kept trace with a fresh evaluation (`expect_trace_is_fresh`), and the
  kept reach store with a fresh index: keep that for anything that writes.
- Integers are `integer` (`modules/integer/hpp/value_objects/integer.hpp`, Boost's `cpp_int`), defined by the
  integer domain, not the core: exact, never overflows. Don't use built-in integer types for literal values.
- **No named variables**: a param is an index into its expression's arguments (`0 … n−1`). Don't add a named variable,
  and don't add a free variable.
- **No inheritance** beyond the manifest naming trick, unless the user explicitly approves it.

## Build & test

- `make run_tests` builds and runs the three test binaries, `build/{core,modules,solvers}_debug_fast`.
  `--gtest_filter=...` narrows a run.
- `make run_valgrind` runs a fixed subset of the tests under Valgrind, on the `_debug_fast` binaries, and fails on any
  lost block or memory error. The subset is the `*_VALGRIND_TESTS` gtest filters in the makefile: a new test that
  moves, drops or owns memory is kept in it, and a slow one that only repeats others is left out there. Run it after
  every change that touches ownership.
- The makefile `find`s every `.cpp` under `core/cpp`, `modules/*/cpp` and `solvers/*/cpp` (one library) and every
  test under each package, and adds `modules/*/hpp` and `solvers/*/hpp` to the include path: a new file, domain or
  solver needs no registering.
- `make run_benchmark` builds `build/benchmark` (optimized) and runs `solvers/*/test/benchmark/`: composite problems
  solved end to end by each runtime, each checked on held-out inputs and against a reference size a person would
  write. It prints one `BENCH <strategy> <problem> solved|UNSOLVED nodes= reference= seconds=` line per run; filter
  with `--gtest_filter='*Eager/<problem>'` (or `Greedy`, `Core`). It is not part of `run_tests` (minutes, not seconds).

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
