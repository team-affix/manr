# MANR development prompt: constraints for every change

You are developing MANR, a symbolic expression reduction engine in C++20 for abstractive machine learning: given a
data set, find the smallest symbolic expression that reproduces it. MANR reduces by **semantics-based reduction**; a
solver of this class is a **Richter solver**. This prompt lists what is DECIDED. Every change you make must satisfy
every constraint below (numbered `I`, `A`, `R`, `T`, `P`); iterate until it does. Every constraint is a gate.

**Everything this prompt does not require is yours to decide.** The current code and
`docs/semantics-based-reduction.md` contain one way of meeting these constraints: how the trace is stored (records,
invocations, sites), how prospective work is kept apart (scratch and acceptance), how steps are counted and refunded,
how nodes are identified, how values and types are represented, the exact policies of the laws. Keep what serves you
and redesign what does not, as long as every constraint still holds, and keep the design document describing what
the code does.

Before design work, read `docs/semantics-based-reduction.md` (the design), `docs/open-questions.md` (what is NOT
decided), `CLAUDE.md` and every file in `.claude/rules/`. Where those files demand something this prompt leaves out or
relaxes, this prompt wins: that covers `operator<=>` on value objects, and every description of the current design in
`CLAUDE.md` ("What this is", "Layout" notes on the trace and bodies), which describes the code as it stands and does
not bind you. Report any other disagreement.

---

## Part 1. Ideation: what the system is

### 1.1 The problem

- I1. A data set `D` is a finite set of input/output pairs. A model fits `D` when it reproduces every pair exactly.
  The goal is the fitting model with the **fewest nodes** over a fixed set of primitives. Behaviour off `D` is chosen
  only by smallness.
- I2. A data point whose output is unknown (a missing label) constrains nothing, so it is left out of the data set
  rather than fitted.

### 1.2 The invariant

- I3. **Every state the search holds is a closed expression that fits `D`**, with no free variables, holes,
  placeholders or unknowns of any kind.
- I4. **No residual goals.** Nothing in a state is an obligation still to be discharged, and there is no constraint
  solving or constraint propagation between rules. Never propose these, not even as a rare escape hatch.
- I5. The search **starts by synthesis at the root**: `D` is handed to the synthesizers like any cut's data set. If no
  domain synthesizer fits it, the always-succeeding **lookup synthesizer** writes `D` as a lookup table for reduction
  to shrink.
- I6. **Soundness by induction**: the start state fits `D`, and every rewrite leaves the outputs on `D` unchanged. No
  rewrite path may change an output on `D`.

### 1.3 Syntax and values

- I7. **Syntax and values are separate**: nothing converts syntax to a value (no `quote`), and data never contains
  functions.
- I8. A **param** is an index `0 … n−1` into its body's arguments. There are no named variables and no free variables
  anywhere.
- I9. **Every body is pure**: it reads only its own params. A value it needs from outside is passed in at runtime (by
  partial application), never captured in syntax.
- I10. **Function values** are a definition plus captured arguments, made at runtime and never containing syntax;
  partial application is an ordinary primitive. Function values are **not canonical and never compared**: a function
  is judged only by the canonical values it produces when used.

### 1.4 Cuts and seen inputs

- I11. A **cut** is a connected set of nodes within one body. It never spans contexts and never descends into a body
  it calls (a call is an atom), though it may contain a call, whose arguments stay in the caller's context. Its
  output is the edge leaving it; its inputs are exactly the edges it severs plus the implicit inputs of I12.
- I12. **When a cut includes a leaf** (a param or a constant), the cut takes every argument of its body as an input,
  each once however many leaves it includes. This is what lets a constant be replaced by a term over the arguments
  (`4` by `x * x`) or one param by another. A cut has no other inputs.
- I13. The **seen inputs** `I_j` of a cut `j` are the distinct input tuples arriving at it while the root is evaluated
  on `D`, each with the output the cut produced, including every per-element tuple in bodies run by `map` or `fold`.
  The root cut's seen inputs are exactly the inputs of `D` with the labels as outputs, so fitting the data is the rule
  applied at the root.

### 1.5 The one rule

- I14. **A candidate `t` can replace a cut `j` iff `t ≡ j (mod I_j)`**: under some wiring of `t`'s inputs to `j`'s
  inputs (inputs may be ignored or read more than once), `t` reproduces `j`'s output on every tuple `j` saw. Whether
  `t` meets this is decided by evaluating `t` on those tuples.
- I15. **Laws within one context are instances of the one rule**, holding on every input, and may skip the check only
  as an optimization. There is no second kind of within-context rewrite.
- I16. **A cut producing a function value is never replaced.** Cuts may take function values as inputs: the candidate
  calls them, and outputs are compared as canonical values.
- I17. **Extension is guaranteed**: whenever cut `B` extends cut `A` (`I_B ⊇ I_A` under some wiring, and `B` produced
  the same outputs as `A` on `I_A`), `B` satisfies the rule for `A`, and the system accepts `B` as a replacement for
  `A` on that ground.
- I18. Cheap filters that are only necessary conditions may **reject** candidates, never accept them.

### 1.6 Laws between contexts

- I19. **Inlining a call** to a body is a domain-free law that needs no cut, no check and no evaluation: the callee's
  syntax takes the call's place with each param replaced by its argument, and an argument the callee never reads is
  removed.
- I20. **Extracting a cut** into a helper body is a domain-free law, the mirror image of inlining, that needs no check
  and no evaluation: the cut's nodes become a new body whose params are the cut's inputs, and a call to it takes the
  cut's place.
- I21. Domain laws (`x + 0 → x`, definitional unfold/fold of a primitive, normal forms) are supplied by domains, never
  by the core.

### 1.7 Where candidates come from

- I22. Candidates come from **at least** the expression itself (another cut: sharing, extracting helpers), bottom-up
  **enumeration** of small terms with observational equivalence on the seen inputs, and **synthesizers**
  (interpolation, linear solve, mod-2 solve, recurrences; essential for constants). Every candidate, whatever its
  source, faces the same check.
- I23. **Reduction and synthesis meet only through a small data set**: rows of input values (explicit and implicit,
  read on the same row), each with the output it must give. A synthesizer cannot tell whether it fits the root or a
  deep cut.
- I24. **Detectors are eager**: they resolve unknowns internally and emit a finished closed term or nothing; an
  unknown never enters a search state, and coupled unknowns are solved jointly by one detector. Detectors decompose
  only where the inverse is deterministic (one concrete sub-data set per point).

### 1.8 Goals and scope

- I25. **The target is recovering essentially anything**: from data alone, the system recovers functions built from
  arbitrary primitives across domains (algebra, polynomials, trigonometry, Boolean logic, programs), aiming at close
  to 100% of problems. Mechanisms are domain-free and general wherever possible; a mechanism that serves one domain
  lives in that domain.
- I26. **A primitive is added only for a very common concept**, as common as `reverse` is for lists. Less common
  concepts are built from existing primitives and found by detectors and synthesizers.
- I27. **Every rewrite is local**: justified only by its cut and the tuples that reach it, or by a law holding on
  every input. Nothing outside the cut enters its justification, and inside a body a param is known only through what
  reaches the cut. There is no global scope, and every body is reduced the same way whoever calls it.
- I28. **MANR fits data exactly; handling noisy or real-world data is a way of using it, not part of it.** No
  component of the core, a domain or a solver is built for a strategy such as encoding observations as Boolean
  labels.

### 1.9 What is not decided

- I29. Anything listed in `docs/open-questions.md` is not decided. A question counts as decided only when the decision
  and its reason are recorded in `docs/semantics-based-reduction.md` and the question is removed from
  `docs/open-questions.md`. The code never silently decides an open question.

---

## Part 2. Architecture: how the ideas are realised

### 2.1 Definitions and types

- A1. **Primitives and bodies are called the same way**: whatever calls a definition (the evaluator, a higher-order
  primitive) never asks which kind it is.
- A2. **Signatures are monomorphic**: fitting is an equality test, never type inference. Polymorphic primitives are
  C++ templates expanded into one definition per type.
- A3. Each base type's **value equality is supplied by the domain that defines the type**. Function types have no
  equality. Canonical forms are each type's own business (`2/4 == 1/2`).

### 2.2 Evaluation and the trace

- A4. **Every call of every definition, primitive or body, is charged against a step budget** that is the same for
  every data row, so nothing runs uncharged and an evaluation that exceeds the budget is abandoned deterministically.
- A5. The only evaluation failures are limits: the step budget, and a primitive refusing to build a value past its
  size limit. Partial functions return an optional.
- A6. The system keeps a **trace** of evaluating the model on `D`, and the kept trace **always equals a fresh
  evaluation** of the current model on `D`.

### 2.3 Replacing a cut

- A7. Checking a replacement **evaluates only the candidate**, on the tuples the cut saw; nothing else in the model is
  evaluated again.
- A8. **Checking a candidate never changes the model or its trace.** Work done to check a candidate is dropped, or
  kept only when the replacement is written; nothing from an unwritten candidate is ever read as part of the model's
  trace.
- A9. **Writing** a replacement that has passed its check evaluates nothing further.

### 2.4 Layers

- A10. **The core is domain-free**: no part of the core names a domain or anything a domain defines. Domains may name
  each other.
- A11. Three layers, each depending only on those above: `core/` (domain-free), `modules/<domain>/` (one domain each)
  and `solvers/<solver>/`.
- A12. Every file in `modules/<domain>/` carries the domain's prefix. Each module uses `hpp/value_objects/`,
  `hpp/rules/` (laws and detectors, one per file), `hpp/synthesizers/` (one per file), `hpp/infrastructure/`, `cpp/`
  and `test/{unit,integration}/`.
- A13. Code under `solvers/<solver>/` only composes core and modules: manifests in `hpp/value_objects/`, runtimes in
  `hpp/runtime/`.

### 2.5 Infrastructure roles

- A14. Every infra is **active** or **passive**, never both.
  - **Active**: the doer of one verb, with exactly **one** public function, that verb (named as A22 says).
    Constructor and destructor aside, nothing else is public.
  - **Passive**: a simple store; public functions are only plain accessors/mutators; no searching, deciding,
    computing or transforming. Interning (find-or-insert) is allowed; reaching for collaborators to build what it
    stores is not. A store that keeps links between its entries keeps them itself, so callers cannot desynchronize
    them.
- A15. If a part of the system cannot be laid out this way, the design is wrong: iterate until every infra is one
  doer or one simple store.

### 2.6 Composition

- A16. Rules (`rules/`) and synthesizers (`synthesizers/`) keep the shape their layer defines (to be fixed with the
  first domain). Manifests are value objects (public constituents in dependency order, constructor only, own
  constituents by value, never compared). Runtimes are non-templated facades in `hpp/runtime/` with several public
  functions, no public data, owning their manifest privately and delegating everything.

### 2.7 Dependency injection

- A17. **Swap behaviour with templates, never inheritance** (the one exception is the manifest naming trick
  `struct x_t : y<...> { using y<...>::y; };`). Collaborators are **template parameters**, injected **by reference**,
  never named as concrete types (even with one implementation). Only value objects and small state are owned
  (manifests excepted).
- A18. Logic two or more types need is its own active infra, injected into each; never a free function, and never a
  helper copied into a second type.
- A19. **One template parameter per invoked capability**, named `I<Capability>` after the method called (`IParse`,
  `IMakeLiteral`), never after a concept (`IRegistry`, `IFrameHub`). N methods called on one object = N parameters.
  Several collaborators sharing a capability are `I<Capability>0`, `I<Capability>1`. Orchestrators name each slot
  after its per-method capability. Choose a strategy by which collaborator is injected, never by branching on a
  variant inside.

### 2.8 Design discipline

- A20. **One concept, one mechanism**, reused across the system; crisp boundaries and vocabulary; nothing may be able
  to desynchronize: derive state rather than store a copy of it.
- A21. **Paired operations are exact mirror images** (same participants, reverse order); asymmetry signals a wrong
  design. Two types that play the same role have the same shape: same public surface, same names for analogous
  operations.

### 2.9 Naming

- A22. **Every piece of the architecture has a very short, strong, sensible name that says accurately what it does**:
  every type, infrastructure, value object, rule, synthesizer, manifest and runtime, and every public function. Names
  use plain, conventional programming words a reader understands at once; never vague, invented or catch-all words
  (`manager`, `handler`, `helper`, `util`, `data`, `info`, `process`, `do`), and never a name that says less or more
  than the thing does. A name that cannot be made short and accurate means the design is wrong: split the type or
  rethink its job until it can.
- A23. **An active infrastructure is named as the doer of its verb, and its one public function is exactly that
  verb**: `parser::parse`, `normalizer::normalize`, `evaluator::evaluate`. When the verb names its object, the doer
  names it too: `cut_reader::read_cut`, `literal_maker::make_literal`. Never the verb itself as the type name
  (`parse`), never a concept (`normal_forms`), and never a public function named anything but the type's verb. The
  one exception is a functor handed to a standard container or algorithm (a hasher, a comparer), whose verb is
  `operator()`.

---

## Part 3. Implementation rules (non-test source: `core/`, `modules/`, `solvers/`, `bench/`)

### 3.1 Basics

- R1. `docs/semantics-based-reduction.md` records every requirement of Parts 1 and 2. The implementation realises
  every requirement it records; it may go beyond the document, but nothing in it contradicts the document.
- R2. MANR is written in C++20 and builds as C++20.
- R3. The submodules `googletest/`, `multiprecision/` and `boost_config/` are never edited.
- R4. Integers used for literal values are of type `integer` (Boost `cpp_int`), never built-in integer types.

### 3.2 Types

- R5. `struct` only, never `class`. One outermost type per file; file name = type name (snake_case). Two types share a
  file only for a genuine unbreakable circular dependency.
- R6. No public member variables except in value objects. **Value objects**: public data, built with designated
  initializers, only construction-helper member functions. `operator<=>` is not required.
- R7. No default member initializers; initialize in the constructor's init list (comma-first style).
- R8. Minimal public surface: only what callers invoke. One constructor, one destructor; no overloads of anything.
- R9. No default arguments, except a **limit parameter** (caps, counts, bounds, step budgets), defaulted to a constant
  named exactly `k_<module>_default_<parameter>` in that type's header. No optional arguments or optional template
  arguments. No `explicit` on constructors.
- R10. **No free functions** (only `main`): no namespace-scope helpers, no `static`/anonymous-namespace helpers in a
  `.cpp`, no template functions. A step one type needs is a private member (static if stateless); logic two or more
  types need is an injected active infra (A18).
- R11. **No lambdas, no `std::function`**, except deferred rewrite thunks, GMock actions, a `std::visit` visitor that
  is genuinely generic (never re-splitting on type), and the one type-erased callable through which every definition
  runs (A1).
- R12. Nested types only as genuine private implementation details. No `friend`.

### 3.3 Headers and templates

- R13. `#ifndef`/`#define` guards named `FILE_NAME_HPP`; never `#pragma once`. Includes: standard headers, then
  project headers, then `"debug_assert.hpp"` last; a `.cpp` includes its own header first. Every file ends with one
  newline after `#endif`.
- R14. Non-templated types: declarations in `.hpp`, definitions in `.cpp`; no implementation in the header.
- R15. Templated types: everything in the header, but members declared with `;` inside the struct and defined after
  it, using a `#define X_TEMPLATE` / `#define X` macro pair `#undef`'d at the end.

### 3.4 Naming and simplicity

- R16. snake_case for files, types, functions. Members (private and injected) end in `_`. Template capability params
  start with `I`. Compile-time constants `k_`. Local container aliases name their role (`map_t`, `vec_t`), private.
- R17. Names say what calling does, not when/why: verbs `find_` (may return empty), `try_` (may have no effect),
  `intern_`, `visit_`, `propagate_`, `refresh_`, `log_`. Never `check_`, `ensure_`, `after_`, `before_`, `sole_`,
  `existing_`.
- R18. No single-letter or cryptic names, except `e` (the expression a component is handed) and established
  mathematical notation. Name what is counted (`member_count`, not `count`). Bind non-obvious conditions to a named
  `const bool`.
- R19. Extract a function only for 2+ call sites, recursion, or a subfeature worth its own test; otherwise inline.
- R20. Minimise nesting: invert conditions and exit early. **Never a `for` loop inside an `if`.** Locals `const`.
  `std::optional` read with `.has_value()` / `.value()`.
- R21. **Simplest thing that works.** DRY is a tool, not a goal.

---

## Part 4. Test requirements

Test code follows these rules, not Part 3.

### 4.1 Coverage

- T1. **Every public function of every non-test type has tests.**
- T2. **Every evaluation path of every public function is tested**: every outcome of every branch, every early
  return, every failure (an exception thrown, an empty optional returned, a candidate refused), and every loop run
  zero times, once and more than once. Collections and recursive or infinite structures are not enumerated by size or
  shape beyond that: one representative per path is enough.
- T3. **The whole system is tested end to end**: for each solver, tests drive its runtime from a data set to a
  recovered model and assert that the model fits the data exactly and has the expected size. There is at least one
  such test for every domain and for the lookup-table fallback.
- T4. **Tests check, after every kind of rewrite** (a replacement, each law between contexts, each domain law), that
  the model's outputs on `D` are unchanged and that the kept trace equals a fresh evaluation of the current model on
  `D` (I6, A6).
- T5. Each synthesizer has unit tests in isolation that give it rows and assert the returned term, and a test where it
  returns nothing.
- T6. Each law and detector has tests where it fires and tests where it does not.

### 4.2 Unit tests

- T7. A **unit test** verifies exactly one real component, the SUT. Every collaborator is a GMock mock passed as the
  SUT's template parameter; no second real infrastructure type is wired in. Call the concrete SUT directly.
- T8. Prefer observable outcomes; use `EXPECT_CALL` for delegation contracts and `ON_CALL` for default stubs. Avoid
  `Times(0)` on unrelated methods unless the test is about a call that must not happen.
- T9. Test values (expressions, rows, values) are built on the stack by default. A real interning store is used only
  when the behaviour depends on interning; if the SUT is given that store as a collaborator, the test is an
  integration test.

### 4.3 Integration tests

- T10. An **integration test** is required when correctness depends on real interning or on several real components
  together (the trace, ownership, writing a rewrite). It uses real implementations for every type in the slice,
  mocks only types outside it, and asserts end-state and cross-component invariants.
- T11. Integration tests do not duplicate unit coverage: each checks something that only appears when the real
  components work together.

### 4.4 Mocks

- T12. Every test double is a GMock mock: a `struct` exposing `MOCK_METHOD`s, supplied as a template parameter, with
  no inheritance and no `override`, named `Mock` + the capability (`MockParse`). No hand-rolled `fake_*`,
  `recording_*` or `noop_*` doubles, and no mutable recording fields where `EXPECT_CALL` can assert the same contract.
- T13. `NiceMock` by default; `StrictMock` (or a plain mock) only to prove an exact sequence or count of calls.
- T14. A collaborator's overloaded or `unique_ptr`-taking methods are mocked as the GMock rules require: distinct
  mock names forwarding to one another, and double parentheses around `unique_ptr` parameters.

### 4.5 Layout and fixtures

- T15. GoogleTest + GoogleMock. Unit tests in `<package>/test/unit/<component>.cpp` with fixture `ComponentTest`;
  integration tests in `<package>/test/integration/<component>.cpp` with fixture `*IntegrationTest`; both directories
  flat; `<package>/test/main.cpp` is each package's entry point.
- T16. One fixture `struct … : public ::testing::Test` per component (or integration slice), holding the SUT, its
  mocks and shared inputs, so test bodies do not rebuild them. Mocks and fixtures live in an anonymous namespace.
  `TEST_F` over bare `TEST`; names are behaviour sentences. Helpers are few and flat: a fixture member or a small
  named struct, and no helper calls another helper.

### 4.6 Integrity

- T17. **Never weaken, delete or skip a test to make it pass.** A failing test is a suspected production bug unless
  setup, lifetimes or definitions in the test are wrong; fix only the test's own bugs. When asked only to write
  tests, never touch non-test source, and leave discovered bugs failing.
- T18. The whole test suite passes under `make run_valgrind` with no lost blocks and no memory errors.

---

## Part 5. Process and done criteria

- P1. The repository is a working project: it builds, its tests pass (`make core_debug_fast &&
  ./build/core_debug_fast`, or `make run_tests`), and its solver runs end to end on data sets to recover the smallest
  exact symbolic models it can find.
- P2. After any change that touches ownership, `make run_valgrind` reports **no lost blocks and no memory errors**.
- P3. Every constraint in Parts 1–4 holds; for each changed file, re-read Part 3 against it.
- P4. `docs/semantics-based-reduction.md`, `docs/open-questions.md` and `CLAUDE.md` match the code: no stale words,
  no claim the code does not keep, built/not-built lists current.
- P5. When a smell shows while building, stop and redesign; do not patch around it. Hold a very low tolerance for bad
  design anywhere: this becomes a production tool used by many.
- P6. Commits: short, lowercase, past tense. Branches `feature/`, `enhancement/`, `bug-fix/`.
- P7. Reports to the user are terse: what changed, what is verified, what is not. Do not ask the user to validate
  design; decide, and record the decision.
