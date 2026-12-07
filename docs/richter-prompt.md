# MANR development prompt: constraints for every change

You are developing MANR, a symbolic expression reduction engine in C++20 for abstractive machine learning: given a
data set, find the smallest symbolic expression that reproduces it. MANR reduces by **semantics-based reduction**; a
solver of this class is a **Richter solver**. This prompt lists what is DECIDED. Every change you make must satisfy
every hard constraint below (numbered `S`, `R`, `T`, `P`); iterate until it does. Items marked **guidance** are
judgment, not gates: weigh them and say how you weighed them.

Before design work, read `docs/semantics-based-reduction.md` (the design), `docs/open-questions.md` (what is NOT
decided), `CLAUDE.md` and every file in `.claude/rules/`. If this prompt and those files disagree, the files win and
you report the disagreement.

---

## Part 1. Semantics: what the system means

### 1.1 The problem

- S1. A data set `D` is a finite set of input/output pairs. A model `M` fits `D` when `M(in) = out` for every pair.
- S2. The goal is the fitting model with the **fewest nodes** over a fixed set of primitives. Off `D` a model may do
  anything; its behaviour there (its generalization) is chosen only by smallness.

### 1.2 The invariant

- S3. **Every state the search holds is a closed expression that fits `D`.** No free variables, no holes, no
  placeholders, no unknowns of any kind in a state.
- S4. **No residual goals.** Nothing in a state is an obligation still to be discharged. No constraint solving or
  constraint propagation between rules. Never propose these, not even as a "rare escape hatch".
- S5. The start state is **synthesis at the root**: `D` is the root cut's data set, handed to the synthesizers like
  any other. If no domain synthesizer fits it, the **lookup synthesizer** (always succeeds) writes `D` as a lookup
  table, which reduction then shrinks.
- S6. Soundness is by induction: the start state fits `D`, and every rewrite leaves the outputs on `D` unchanged.
  Any rewrite path that could change an output on `D` is a bug.

### 1.3 Cuts and seen inputs

- S7. A **cut** is a connected set of nodes within **one** context (one body). Its output is the edge leaving it.
  Its **inputs** are exactly the edges it severs: edges from its nodes to children outside it, plus the implicit
  edges below.
- S8. **Every leaf takes all of the context's arguments as implicit inputs.** A param picks one; a constant ignores
  all. A cut containing a leaf therefore has every argument of the body as an input, each once however many leaves
  it contains. (So the cut `4` in a body with param `x` may be replaced by `x * x`; the cut `x` by another param.)
  Do not invent any other implicit or declared extra inputs. Captures are never cut inputs.
- S9. A cut is named by **node IDs**: its **root** (whose output is the cut's output) and its **frontier** (the nodes
  just below its severed edges, outside it, one input each, read left to right). Never by positions or paths.
- S10. The **seen inputs** `I_j` of cut `j` are the distinct input tuples arriving at `j` while the root is evaluated
  on `D`, each with the output `j` produced. A cut in a body run per element (by `map`, `fold`) can see more tuples
  than `D` has rows.
- S11. The **root** is the cut of the whole model: its seen inputs are the inputs of `D`, its outputs the labels.
  Fitting the data is the rule applied at the root.
- S12. A cut never spans contexts: its whole frontier is seen in one invocation. A cut never descends into a body it
  calls (a call is an atom), but may contain a call to a body. The arguments of a call stay in the caller's context.

### 1.4 The one rule (semantic equivalence modulo seen inputs)

- S13. **A candidate `t` can replace a cut `j` iff `t ≡ j (mod I_j)`**: there is a wiring of `t`'s inputs to `j`'s
  inputs such that `t` produces, on every tuple in `I_j`, the output `j` produced there.
- S14. `t` is a **function definition** (the candidate). It takes `j`'s inputs in order (the severed edges left to
  right, then, if `j` holds a leaf, every argument of the body) and returns `j`'s output. It may ignore some inputs
  and read one more than once. It need not appear anywhere already.
- S15. `t` is **checked by calling it** on what `j` saw in every row, into scratch. Nothing about `t` is
  materialized or stored in advance (no "known graph").
- S16. **Writing** a replacement swaps the cut's nodes for **one call to `t`**, with **no evaluation**. Inlining that
  call afterwards (a law) leaves `t`'s syntax in place.
- S17. Removing an input subtree the candidate does not read happens when the call is inlined; it is sound because
  each subtree has one owner and is pure.
- S18. **Laws within one context are the same rule**, holding on every input (so on any `I_j`). A law may skip the
  check as an optimization; there is no second kind of within-context rewrite.
- S19. **A cut that produces a function value may never be replaced** (that would require comparing functions).
  A cut may *take* function values as inputs: the candidate calls them, and outputs are compared as canonical values.
- S20. A candidate that reaches the cut's own body (syntactic recursion) is refused.
- S21. Disjoint cuts commute; replacing an inner cut leaves an enclosing cut's function on its seen inputs unchanged;
  overlapping, non-nested cuts must be re-checked after either is replaced. Incremental: a replacement evaluates the
  candidate on the cut's rows and nothing else.

### 1.5 Laws between contexts (syntax-based, domain-free)

- S22. Rewrites that move computation between contexts are **laws**: they hold on every input, need **no cuts, no
  check and no evaluation**. The core has two, and they are **mirror images**:
  - **Inlining a call** to a body: copies of the callee's nodes take the call's place, each param replaced by its
    argument. An argument no param reads is removed. A param read more than once needs its argument more than once:
    an argument that is one of the caller's own params is duplicated; a computed argument is never duplicated, so
    such a call is not inlined. Primitives are never inlined.
  - **Extracting a cut** into a helper: the cut's nodes move into a new body whose params are the cut's inputs, and a
    call to it takes the cut's place.
- S23. Both laws move **records** between invocations as they move nodes between bodies, so the trace stays exact
  without re-evaluation.
- S24. Domain laws (`x + 0 → x`, definitional unfold/fold of a primitive, normal forms) are supplied by domains, never
  by the core.

### 1.6 Extension

- S25. Cut `B` **extends** cut `A` when `I_B ⊇ I_A` under a fixed wiring and `B` produced the same outputs as `A` on
  `I_A`. Extension implies `B ≡ A (mod I_A)`, is read off the trace with **no evaluation**, is **transitive** (a
  preorder, indexable), and is a proof, so it may accept.
- S26. A cheap filter that is only a necessary condition may only **reject**, never accept.

### 1.7 Where candidates come from

- S27. Every candidate comes from one of: **the expression itself** (another cut; sharing, extracting helpers),
  **enumeration** (small terms bottom-up with observational equivalence on the seen inputs), or **synthesizers**
  (terms computed from a cut's seen inputs and outputs: interpolation, linear solve, mod-2 solve, recurrences;
  essential for constants). All feed the same check.
- S28. **Reduction and synthesis are decoupled.** Their only seam is a small data set: rows of input values (explicit
  and implicit, read on the same row) with the output each must give. A synthesizer cannot tell whether it fits the
  root or a deep cut. Each synthesizer is tested in isolation: given rows, assert the returned term.
- S29. **Detectors are eager**: they resolve unknowns internally and emit a finished, closed term, or nothing. An
  unknown lives only inside a detector's own computation and never enters a search state. A detector decomposes only
  where the inverse is deterministic (one concrete sub-data set per point). Coupled unknowns are solved jointly by one
  detector, never by constraints passed between rules.
- S30. Unknown outputs constrain nothing; such points are dropped.

### 1.8 Representation

- S31. **Syntax and values are separate.** Nothing converts syntax to a value: no `quote`. Data never contains
  functions.
- S32. A **value** is a C++ payload alone (`std::any`), carries no type, and must be cheap to copy (copied at every
  call and into every record).
- S33. A **type** is interned: a **base type** is a C++ type keyed by `std::type_index`; a **function type** is a
  signature of interned types. Types are built bottom-up, so **no type is recursive**. Signatures compare by pointer.
  Signatures are **monomorphic**: fitting is an equality test, never inference; polymorphic primitives are C++
  templates expanded into one definition per type.
- S34. Each base type has one **type descriptor** (its equality), made by its domain, found **only** in the one type
  table, inserted once. Function types have none. Canonical forms are the type's own business (`2/4 == 1/2`).
- S35. A **node** is a **param** (an index `0 … n−1` into its body's arguments), a **call** (a definition plus child
  nodes) or a **reference** (a definition as a function value). Every node has a **globally unique ID, never
  reused**. Calls are not curried. **No named variables, no free variables**, ever.
- S36. A **function definition** is a name, a function type and an erased callable. It runs the same way whether it is
  a primitive or a body; the evaluator never asks which. Its address is its identity (no ids, no central registry).
  A body's definition type is read off the body. A **literal** is a nullary primitive holding its value; synthesizers
  create them on demand.
- S37. A **body** is one function's syntax: parameter types and a **tree** of nodes (every node one parent; the same
  subterm twice is two nodes). Its address is its identity. Bodies are **flat** (none defined inside another),
  **pure** (read only their own params; capturing happens at runtime by partial application), and **no body reaches
  itself** through calls or references. Bodies are **not contracted** (equal syntax stays two definitions). A call to
  a body with arguments is a `let`. The model is a body whose params are the inputs of `D`. A context is one body;
  its rows come from every invocation whoever calls it.
- S38. **Function values** are a definition plus captured arguments, made at runtime, never containing syntax.
  Partial application is an ordinary primitive. Function values are **not canonical and never compared**; a function
  is judged only by the canonical values it produces when used.
- S39. Both eager and lazy branches exist; an arm never run has no rows (empty seen set).

### 1.9 The trace

- S40. Running a body makes an **invocation**: its arguments and one **record** per node. A **record** is a node's
  output, its steps, and the invocations made there, **which it owns**. The trace is a forest under the **data rows**
  (one model invocation per row of `D`, owned by no record). Destroying a record destroys everything made under it.
- S41. An invocation knows its **site** (owning invocation and node); it is set when a record is put in and cleared
  when one is taken out, so they cannot disagree.
- S42. An invocation is **scratch** until **accepted**. **Prospective work never writes**: it makes scratch, which is
  dropped or accepted. No row of an unaccepted candidate is ever read as real.
- S43. Invocations are not deduplicated (until something needs it).
- S44. The kept trace must always equal a fresh evaluation of the current model on `D` (outputs, steps, subcalls,
  sites, data-row steps).

### 1.10 The step budget

- S45. A **step** is one call of a definition, charged inside the callable (one place), so nothing runs uncharged.
- S46. Every data row has the same **budget**; the counter drops per step and evaluation is abandoned by throwing at
  zero, deterministically. A record's steps are what its node's callable consumed (its own call and everything it
  ran, its children not).
- S47. A data row stores the steps it took; its **slack** = budget − steps is computed, never stored, so it cannot
  drift.
- S48. Preparing a replacement gives each data row **one counter** for all its rows: slack plus the steps the cut
  frees there. A data row's rows are judged together. The counter may be conservative (refuse a fitting candidate),
  **never** permissive (accept one that does not fit).
- S49. The only evaluation failures are limits: the budget, and a primitive refusing to build a value past its size
  limit. Partial functions return an optional.

### 1.11 Reading, preparing, writing

- S50. **Reading, preparing and writing are separate; only writing changes the model.**
  - Reading a cut gives its region (interior, edges, whether it holds a leaf), its signature, and one row per
    invocation of its body (seen tuple, output, freed steps). Invocations the cut's own interior made are not rows.
  - Preparing calls the candidate on every row into scratch; one disagreement, or a counter at zero, refuses the
    candidate and drops everything made.
  - Writing evaluates nothing: the cut becomes one call node; in every row the interior's records are taken out and
    the candidate call's finished record put in; what it made is accepted; every record above, up to the data row, is
    told the step difference. Records taken out are dropped at the end.

### 1.12 Core and domains

- S51. **The core is domain-free.** It owns: types, the type pool and table, definitions, nodes, bodies, the body
  table; evaluation, the trace and the step budget; cuts; the rule (prepare, write); the laws between contexts; later
  cut enumeration, the enumerator, the lookup synthesizer, extension, printer, size measure, search.
- S52. **A domain supplies** primitives, types with descriptors, laws and normal forms, synthesizers (registered by
  cut type signature) and deterministic inverses, and cheap filters. **Domains never name each other**; they meet
  through types and the one fitting service.
- S53. Anything listed in `docs/open-questions.md` is not decided. You may decide one only by recording the decision
  and its reason in the design doc and removing it from the open questions. Never decide one silently in code.

### 1.13 Guidance (judgment, not gates)

- G1. End goal: recover essentially anything (arbitrary functors across algebra, polynomials, trig, Boolean,
  programs), ~100% of the time; prefer domain-free, generalizing work.
- G2. When you add a general detector, keep the specific ones it overlaps: they make common cases fast. Speed comes
  from special cases now; a generic layer that guarantees the minimal form comes later, without replacing them.
- G3. Most rules should strictly shrink the expression; justify a same-size rewrite; growth only inside a detector.
- G4. Primitives only for very common concepts (e.g. `reverse` on lists); everything else from general vocabulary.
- G5. Reason locally, like lambda calculus: a rewrite never needs "the whole expression" beyond its cut and rows.
- G6. Using MANR on noisy data (e.g. boolean "observed" labels) is usage, never built into the system.

---

## Part 2. Implementation rules (non-test source: `core/`, `modules/`, `solvers/`, `bench/`)

### 2.1 Layout

- R1. Three layers, each depending only on those above: `core/` (domain-free), `modules/<domain>/` (one domain each,
  every file carrying the domain's prefix; `hpp/value_objects/`, `hpp/rules/` (laws and detectors, one per file),
  `hpp/synthesizers/` (one per file), `hpp/infrastructure/`, `cpp/`, `test/{unit,integration}/`), `solvers/<solver>/`
  (composition only: `hpp/value_objects/` manifests, `hpp/runtime/` runtimes). `googletest/`, `multiprecision/`,
  `boost_config/` are submodules: never edit them.
- R2. Integers for literal values are `integer` (Boost `cpp_int`); never built-in integer types for literal values.
- R3. `DEBUG_ASSERT(cond)` from `debug_assert.hpp` for internal invariants.

### 2.2 Types

- R4. `struct` only, never `class`. One outermost type per file; file name = type name (snake_case). Two types share a
  file only for a genuine unbreakable circular dependency.
- R5. **No inheritance**, except the manifest naming trick `struct x_t : y<...> { using y<...>::y; };`.
- R6. No public member variables except in value objects. **Value objects**: public data, built with designated
  initializers, `auto operator<=>(const T&) const = default;`, only construction-helper member functions.
- R7. No default member initializers; initialize in the constructor's init list (comma-first style).
- R8. Minimal public surface: only what callers invoke. One constructor, one destructor; no overloads of anything.
- R9. No default arguments, except a **limit parameter** (caps, counts, bounds, step budgets), defaulted to a constant
  named exactly `k_<module>_default_<parameter>` in that type's header. No optional arguments or optional template
  arguments. No `explicit` on constructors.
- R10. **No free functions** (only `main`): no namespace-scope helpers, no `static`/anonymous-namespace helpers in a
  `.cpp`, no template functions. A step one type needs is a private member (static if stateless); logic two types
  need is its own active infra, injected. Never copy a helper into a second type.
- R11. **No lambdas, no `std::function`**, except deferred rewrite thunks, GMock actions, and a `std::visit` visitor
  that is genuinely generic (never re-splitting on type). The function definition's erased callable is the one
  sanctioned erased-callable member of the core.
- R12. Nested types only as genuine private implementation details. No `friend`.

### 2.3 Infrastructure roles

- R13. Every infra is **active** or **passive**, never both.
  - **Active**: the doer of one verb, named for the doer (`normalizer`, `cut_reader`), exactly **one** public
    function which is the verb (`normalize`, `read_cut`; `<verb>_<object>` allowed). Functor protocols for standard
    containers may use `operator()`. The verb is plain and conventional. If you cannot name one short clear verb,
    split or redesign: never settle for a compound or vague name.
  - **Passive**: a simple store; public functions are only plain accessors/mutators; no searching, deciding,
    computing or transforming. Interning (find-or-insert) is allowed; reaching for collaborators to build what it
    stores is not.
- R14. Rules (`rules/`) and synthesizers (`synthesizers/`) keep the shape their layer defines (to be fixed with the
  first domain). Manifests are value objects (public constituents in dependency order, constructor only, own
  constituents by value, never compared). Runtimes are non-templated facades in `hpp/runtime/` with several public
  functions, no public data, owning their manifest privately and delegating everything.
- R15. If the layout cannot be met, the design is wrong: iterate until every infra is one doer or one simple store.

### 2.4 Dependency injection

- R16. Swap behaviour with templates, never inheritance. Collaborators are **template parameters**, injected **by
  reference**, never named as concrete types (even with one implementation). Only value objects and small state are
  owned (manifests excepted).
- R17. **One template parameter per invoked capability**, named `I<Capability>` after the method called
  (`IMakeInvocation`, `IReadCut`), never after a concept (`IRegistry`, `IFrameHub`). N methods called on one object =
  N parameters. Several collaborators sharing a capability are `I<Capability>0`, `I<Capability>1`. Orchestrators name
  each slot after its per-method capability. Choose a strategy by which collaborator is injected, never by branching
  on a variant inside.

### 2.5 Headers and templates

- R18. `#ifndef`/`#define` guards named `FILE_NAME_HPP`; never `#pragma once`. Includes: standard headers, then
  project headers, then `"debug_assert.hpp"` last; a `.cpp` includes its own header first. Every file ends with one
  newline after `#endif`.
- R19. Non-templated types: declarations in `.hpp`, definitions in `.cpp`; no implementation in the header.
- R20. Templated types: everything in the header, but members declared with `;` inside the struct and defined after
  it, using a `#define X_TEMPLATE` / `#define X` macro pair `#undef`'d at the end.

### 2.6 Naming and simplicity

- R21. snake_case for files, types, functions. Members (private and injected) end in `_`. Template capability params
  start with `I`. Compile-time constants `k_`. Local container aliases name their role (`map_t`, `vec_t`), private.
- R22. Names say what calling does, not when/why: verbs `find_` (may return empty), `try_` (may have no effect),
  `intern_`, `visit_`, `propagate_`, `refresh_`, `log_`. Never `check_`, `ensure_`, `after_`, `before_`, `sole_`,
  `existing_`.
- R23. No single-letter or cryptic names, except `e` (the expression a component is handed) and established
  mathematical notation. Name what is counted (`member_count`, not `count`). Bind non-obvious conditions to a named
  `const bool`.
- R24. Extract a function only for 2+ call sites, recursion, or a subfeature worth its own test; otherwise inline.
- R25. Minimise nesting: invert conditions and exit early. **Never a `for` loop inside an `if`.** Locals `const`.
  `std::optional` read with `.has_value()` / `.value()`.
- R26. **Simplest thing that works.** DRY is a tool, not a goal. **Paired operations are exact mirror images** (same
  participants, reverse order); asymmetry signals a wrong design. Two types with the same role have the same shape.
- R27. **One concept, one mechanism**, reused across the system; crisp boundaries and vocabulary; nothing may be able
  to desynchronize (derive, don't duplicate, state: e.g. slack is computed, sites are set by the store).
- R28. `body` and `invocation` are passive stores that keep their own links (parent, site); edit only through their
  mutators. Ownership is explicit; invocations and body definitions use custom deleters (`new`/`delete`).
- R29. Lines at most 120 columns.

---

## Part 3. Test requirements

- T1. GoogleTest + GoogleMock. `<package>/test/unit/<component>.cpp` (`ComponentTest`) and
  `<package>/test/integration/<component>.cpp` (`*IntegrationTest`); flat directories; `test/main.cpp` per package.
- T2. **Every new public behaviour has a unit test**: exactly one real SUT, every collaborator a GMock mock passed as
  a template parameter (mocks are `struct`s with `MOCK_METHOD`, no inheritance, no `override`, named
  `Mock<Capability>`). No hand-rolled fakes, recorders or no-op doubles. Prefer `NiceMock`; `StrictMock` only to
  prove exact calls. Call the concrete SUT directly.
- T3. An **integration test** is required when correctness depends on real components together (interning, the
  trace, ownership, writing). Real implementations for the slice; mock only outside it; assert end-state invariants;
  don't duplicate unit coverage.
- T4. **Every integration test that writes ends with `expect_trace_is_fresh()`**: the kept trace (outputs, steps,
  subcalls, sites, data-row steps) equals a fresh evaluation of the current model.
- T5. Fixtures: one `struct … : ::testing::Test` per component holding the SUT, mocks and shared inputs; mocks and
  fixture in an anonymous namespace; `TEST_F` with behaviour-sentence names. Helpers few and flat (no helper calls a
  helper).
- T6. Test values are stack values by default; a real pool only when interning matters (and then the test is
  integration if the pool is the SUT's collaborator).
- T7. Every synthesizer is tested in isolation from rows to the asserted term.
- T8. Every bug found gets a regression test before or with its fix.
- T9. **Never weaken, delete or skip a test to make it pass.** A failing test is a suspected production bug unless
  setup, lifetimes or definitions in the test are wrong; fix only the test's own bugs. When asked only to write
  tests, never touch non-test source, and leave discovered bugs failing.

---

## Part 4. Process and done criteria

- P1. `make core_debug_fast && ./build/core_debug_fast` passes with zero failures (`make run_tests` equivalently).
- P2. `make run_valgrind` reports **no lost blocks and no memory errors** after any change touching ownership (run it
  anyway before declaring done).
- P3. The build has no warnings introduced by the change.
- P4. Every hard constraint in Parts 1–3 holds; for each changed file, re-read Part 2 against it.
- P5. `docs/semantics-based-reduction.md`, `docs/open-questions.md` and `CLAUDE.md` match the code: no stale words,
  no claim the code does not keep, built/not-built lists current.
- P6. **Independent review before done**: a fresh reviewer given the code and the rules (not your conclusions) finds
  no correctness bug and no rule violation; fix what it finds, with regression tests, and review again.
- P7. When a smell shows while building, stop and redesign; do not patch around it. Hold a very low tolerance for bad
  design anywhere: this becomes a production tool used by many.
- P8. Commits: short, lowercase, past tense. Branches `feature/`, `enhancement/`, `bug-fix/`.
- P9. Reports to the user are terse: what changed, what is verified, what is not. Do not ask the user to validate
  design; decide, and record the decision.
