# Semantics-based reduction

MANR finds the smallest expression that reproduces a data set. This note defines how it reduces: every rewrite is
judged by what the expression computes on the data, not by its syntax. It replaces the earlier, syntax-based design
(free variables `?n` as holes, a piecewise with an open catch-all, binders that resolve holes), which is removed.

A solver that reduces this way is a **Richter solver**.

## The problem

A data set `D` is a finite set of input/output pairs. A model `M` fits `D` when `M(in) = out` for every pair. The
goal is the fitting model with the fewest nodes over a fixed vocabulary. Off `D`, a model may do anything: what it
does there is its generalization, chosen only by smallness.

## The invariant

**Every state the search holds is a closed expression that fits `D`.**

- There are no free variables and no holes. A state never contains an unknown.
- There are no residual goals. Nothing in a state is an obligation still to be discharged, so the search never works
  in a region whose validity it cannot yet confirm.
- The start state is synthesis at the root: `D` is the root cut's data set, handed to the synthesizers like any
  other. A domain synthesizer may fit it outright (a polynomial, a Boolean function). If none does, the **lookup
  synthesizer**, which always succeeds, writes `D` as a lookup table: closed, fitting `D` by construction, and large.
  Reduction shrinks it.

Soundness is preserved by induction: the start state fits `D`, and every rewrite keeps the outputs on `D` unchanged.

## Cuts and seen inputs

The model is a body in a flat pool of pure function bodies (see "Representation"). Evaluating it on every input in `D`
sends values along its edges.

- A **cut** is a connected set of nodes within one context. The edge leaving it is its output. Its **inputs** are the
  edges it severs, and only those: the edges from its nodes to children outside it, and the implicit edges below.
- **Every leaf takes all of the context's arguments as implicit inputs.** A param picks one of them; a constant
  ignores them all. Arguments are external to the context, so these edges are not written in the syntax, but a cut
  that contains a leaf severs them. Its inputs then include every argument of the context, each once however many
  leaves it contains. So the cut `4` in a body with param `x` has input `x`, and may be replaced by `x * x`; the cut
  `x` may be replaced by another param.
- The **seen inputs** `I_j` of a cut `j` are the distinct tuples of values that arrive on `j`'s inputs while the root
  is evaluated on `D`. With each tuple comes the output `j` produced for it. A cut in another body can see more
  tuples than `D` has rows: a cut inside the body a `map` runs sees one tuple per element.
- The **root** is the cut of the whole model. It contains leaves, so its inputs are the model's arguments: its seen
  inputs are the inputs of `D`, and its outputs are the labels. Fitting the data is the rule below applied at the root.
- A cut names **positions**, never nodes. A position is the child index taken at each call on the way down from the
  body's root, stored as its parent position and its own child index. A cut is its **root** (a position inside it,
  whose output is the cut's output) and its **frontier** (the positions just below its severed edges, outside it, one
  input each, ordered left to right).
- Positions are interned, and unlike nodes they rely on it: equal positions are one object, compared and hashed by
  address. A position lives as long as something holds it, then leaves its pool.
- Cuts are drawn in the uncontracted tree, where every node has one parent, so a cut has one output. Two occurrences
  of a shared node are two positions: either can be cut, or replaced, alone. Hash-consing shares storage; it does not
  share parents.

A cut's term (its symbolic definition) is a function of its inputs and is the same wherever it appears. Its seen
inputs belong to its position: they depend on the context, and change when the tree around it is rewritten.

## The rule

There are at least two kinds of rewrite: the cut-based rule below, within one context, and rewrites that need no
cuts. Those can be domain-free, like the laws that move computation between contexts ("Laws between contexts"), or
domain-specific.

> **A term `t` can replace a cut `j` iff `t ≡ j (mod I_j)`**: there is a wiring `w` of `t`'s inputs to `j`'s inputs
> such that `(t ∘ w)` produces, on every tuple in `I_j`, the output `j` produced there.

- **`t` need not be a cut.** It is any term: a cut taken from this expression or another, a primitive, or a term a
  synthesizer builds from `j`'s seen inputs and the outputs it must produce on them. It does not have to appear
  anywhere already.
- **`t` is checked by evaluating it on demand**, on the tuples of `I_j`. Nothing about `t` is stored in advance.
- **The replacement.** The nodes of `j` are replaced by `t`, and `t` reads only `j`'s inputs, explicit or implicit.
  It need not read all of them.
- **The wiring** maps each of `t`'s inputs to one of `j`'s inputs. `t` may ignore some, and may read one twice. When
  `t` is proposed for `j` (by a synthesizer, or by enumerating over the input types) the wiring is given. When `t` is
  another cut of the same expression, finding the wiring is part of the check.
- **Cleanup.** A subtree whose edge `t` does not read is left with no parent, and is removed. This is not part of the
  rule: each subtree has one owner, it fed only `j`, and it is pure, so removing it changes no other value.
- **Why it is sound.** `t` reproduces `j`'s outputs on everything that reaches `j`, so every value outside `j` is
  unchanged, and the root still fits `D`.
- **Laws within one context are the same rule.** A law (`x + 0 → x`, reverses cancelling) is a replacement that
  agrees on every input, so it agrees on `I_j` whatever `I_j` is. A law may skip the check; that is an optimization,
  not a second kind of rule.

### Laws between contexts

A cut never crosses a context, so the rule only rewrites within one. Some rewrites change which context a node lives
in: inlining a body, floating a `let`, fusing two `map`s into one body. These are laws: they hold on every input, so
they need no cuts and no seen inputs. They are rewrites of a kind other than the rule. They are domain-free; whether
they live in the core or in a module off the core is not decided.

### Extension: the case read from the trace

Cut `B` **extends** cut `A` when `I_B ⊇ I_A` (under a fixed wiring) and `B` produced the same outputs as `A` on
`I_A`. Extension implies `B ≡ A (mod I_A)`, so `B` can replace `A`. It is worth naming because of how it is decided:

- Extension is read off the trace with no evaluation: both cuts' input/output pairs on `I_A` are already recorded.
  The general rule needs evaluation for the tuples in `I_A \ I_B`, the ones `B` never saw.
- Extension is a proof, not a heuristic, so it may accept. (A cheap filter that is only a necessary condition may
  only reject.)
- Extension is transitive, so it is a preorder over cuts: it can be indexed, and its maximal elements are natural
  representatives to share as helpers.

The general rule reaches further than extension: a term can cover inputs it was never shown, which is where
generalization comes from. A cut `B` that sees nothing at all may still replace `A`, if its term happens to agree on
`I_A`. That is not an unknown: `B` is closed, and one evaluation settles it.

### Sizes and overlap

The rule does not care about size; the objective does.

- **Node count.** The cost of a replacement is `|t| − |j|`. A strictly shrinking search takes only negative changes.
  When `t` is an existing cut shared as a helper, the call and the `let` are paid once and the duplicated body is
  saved.
- **Input count.** `t` may read fewer inputs than `j` has. Dropping an input, and with it the subtree that fed it, is
  often exactly the simplification.
- **Disjoint cuts commute.** A replacement at `j` leaves every value outside `j` unchanged, so every other cut's seen
  inputs and outputs stay as they were. Replacements at disjoint cuts can be checked against one trace and applied
  together.
- **Nested cuts.** Replacing an inner cut leaves the outer cut's function on its seen inputs unchanged.
- **Overlapping cuts** that are not nested share nodes. Replacing one changes the other's interior, so the other must
  be checked again. Its seen inputs are still valid; its term and its cost are not.
- **Incremental tracing.** After a replacement at `j`, only `j`'s interior needs tracing again.

## Where replacements come from

Checking is domain-free. Finding a `t` that passes is search, and that is where knowledge enters. Every candidate
comes from one of three sources, all feeding the same check:

1. **The expression itself.** Another cut of the same expression, as with extension. This compresses: it shares,
   deduplicates and extracts helpers. It cannot invent computation the expression does not already contain.
2. **Enumeration.** Small terms over the cut's input types, bottom up, with observational equivalence on the seen
   inputs. This is the floor that always works, slowly.
3. **Synthesizers.** Terms computed directly from a cut's seen inputs and outputs: interpolation, a linear solve,
   parity by solving mod 2, a recurrence read off consecutive terms. They are essential above all for **constants**:
   no enumerator finds `37x^2 - 1205`, and interpolation finds it at once. Beyond constants a synthesizer is a speedup
   for a shape enumeration would eventually reach.

**Reduction and synthesis are decoupled.** Finding a cut to replace needs no synthesis. Finding what to replace it with
needs no cuts. The seam between them is a small data set: rows of input values with the output each must give. Each row
carries the cut's inputs, explicit and implicit, read on the same row. Reduction produces it from the trace; every
source above consumes it and returns a term that reproduces it, or nothing. `D` itself has the same shape, so a
synthesizer cannot tell whether it is fitting the root or a cut deep inside a body. Each synthesizer is tested in
isolation: given rows, assert the term it returns.

### Eager detectors

A detector that recognizes a hard shape resolves its unknowns **internally** and emits only a finished term, or nothing.
To propose a `fold` whose function is a body `BODY`, it derives the step's input/output pairs and fits `BODY` on them as
an ordinary call (to a synthesizer, the enumerator, or the same fitting service recursively, under a budget). If no body
comes back, it does not fire.

- An unknown lives only inside the detector's own computation and never enters a search state.
- A detector decomposes only where the inverse is deterministic: one concrete sub-data set per point. When an operator
  cannot be inverted to concrete values, no detector decomposes through it.
- Coupled unknowns are solved jointly by one detector (a linear fit solves every coefficient at once), never by
  constraints passed between rules.

### Why holes are not needed

Free variables existed to put off a choice: a rule that produced a subterm could not know that a later rule needed a
specific value somewhere inside it, so it left a hole for the later rule to fill. With matching modulo the seen
inputs, the later rule does not need the value to be there syntactically. It asks whether the position behaves like
the value it needs on what reaches it, and if so replaces it and fires. The choice is verified, not deferred.

The freedom holes gave comes back as semantics: a position no data reaches agrees with anything, and a position
reached by few tuples is weakly constrained. "Don't care" is measured by what reaches a position, not declared.

What this gives up: expression-level existentials (`(?0 + 1)^2 - ?0^2` reducing to `1` by choosing `?0`), data with
unknown inputs, and unknowns coupled across distant positions handled by different rules. Unknown outputs cost
nothing: a point with an unknown output constrains nothing, so it is dropped.

## Representation

There are two spaces, kept separate:

- **Syntax**: the model, written as trees of nodes. It is static while the model is evaluated.
- **Values**: what flows along the edges at runtime, and what invocations hold.

Nothing converts syntax to a value. There is no `quote`: quoted nodes would sit in a context without being evaluated
there, and every position of a context must have an output in each of its invocations. Data never contains functions.

### Values

- A **value** is a payload of any C++ type, and nothing else. It does not carry its type.
- A **type** is an interned value of our own, one of two things:
  - a **base type**: a C++ type, named by its `std::type_index`. A domain that wants a type of its own (a multiset
    beside a list) makes a C++ type of its own, so two types never share a key.
  - a **function type**: parameter types and a return type, themselves types. A function value is typed by the
    signature of what it references, never by its C++ type, which every function value shares.
- Types are built bottom-up from types that already exist, so no type contains itself: there are no recursive types.
- Signatures hold only interned types, so fitting functions together compares pointers and nothing else.
- Each base type has one descriptor, the struct **`type`**, made by the domain that defines the type: its equality,
  its hash and its printer. They live in one **type table**, keyed by `std::type_index`, and are only ever found there.
  A type is inserted once. Function types have none, since function values are never compared.
- Every column has one type, the return type of its producer (or, for a param, the type at that position in its body's
  signature), so the descriptor is looked up once per column, not per value.
- Two values of the same type are equal when the descriptor's equality says so. The core only ever calls that
  equality.
- Canonical forms are the type's own business: a rational type stores itself normalized, so `2/4` equals `1/2`.
  Interning, for pointer-fast equality (strings, trees), is an efficiency choice left to the domain's type.
- Equality and hashing are needed when a cut's rows are deduplicated, and when the check compares a candidate's
  outputs with the recorded ones.

### Function values

- Function values are values made at runtime. They never contain a body's syntax.
- Each body has a **reference**: a nullary definition whose value is that body's function value. It is evaluated like
  any constant.
- **Partial application** is an ordinary primitive on values: it takes a function value and a value, and returns a new
  function value that holds that value. This is how a function captures at runtime (see "Capturing at runtime").
- **`eval`**, in the core, is the one bridge from a value to syntax: it takes a function value and arguments and runs
  the body it names. A primitive that receives a function value (`map`, `fold`) runs it through `eval`.
- **Function values are not canonical.** Two function values are never compared directly, and never count as the same.
  A function can only be compared by what it does when it is used: the canonical values it produces.

### Definitions

Everything a node can call is a **function definition**. There are two kinds:

- A **primitive**: a name, a signature (the parameter types and the return type), and a callable that takes the
  argument values and returns a value. A typed C++ function is wrapped by type erasure: the wrapper unwraps the argument
  values into C++ types, calls the function, and wraps the result back into a value. The signature comes from the C++
  types.
- A **body**: a name, a signature, and a **context ID** into the function pool. The pool maps the ID to the body's
  syntax, and the evaluator runs that syntax. The definition never holds the syntax itself: a body's syntax changes as
  it is rewritten, and each search state has its own pool, while the definition is shared by all of them and never
  changes.

- A primitive is created once, by the module that defines it, and lives as long as that module. Its address is its
  identity: primitives have no ids and no central registry, so modules cannot collide. Context IDs are handed out by
  the pool.
- **Signatures are monomorphic.** Every type is an exact type, so fitting functions together is an equality test,
  never type inference. A primitive that works over many types (`if`, `apply`, `fold`, `partial`) is written once as a
  C++ template and expanded at compile time into one definition per type. The runtime stays simple; the binary grows.
- A **literal** is a nullary primitive that holds its value: `37` is a definition named `37` that returns 37.
  Synthesizers create literals on demand.
- No definition uses inheritance. Primitives and bodies differ only in their data.

### Syntax

A **node** (the C++ type `node`) is one piece of syntax, one of two things:

- A **param**: an index, no children. In a body with `n` parameters, params are `0 … n−1`, filled by the arguments at
  the call site: the 0th argument goes in for param 0, and so on.
- A **call**: a pointer to a function definition, and the argument nodes as children.

- Printing reads the definition's name. A law matches a primitive by comparing the definition pointer with the one its
  module holds.
- Calls are not curried: `fold` runs its function on two inputs at once.
- Nodes are hash-consed: within the syntax, pointer equality is structural equality. This is for memory only.
  Nothing may rely on it: a pool that does not intern must give the same results.
- Bodies are not contracted. Two bodies with the same syntax stay two definitions, and one body can be used from many
  places. Swapping one body for an identical one is a rewrite like any other.
- A call to a body with arguments is a `let`. Compression will produce it. Which part of the system produces it is not
  decided; possibly the core, since it is not domain-specific.

### The function pool and contexts

- Bodies live in a **flat function pool**, indexed by context ID. There is no nesting: no body is defined inside
  another.
- Each search state has its own pool. Rewriting a body changes only that state's entry for its ID, so every call node
  that points to the body's definition stays valid in every state.
- **Every body is pure**: it reads only its own params. Syntax has no captures.
- The **model** is a body. Its params are the inputs of `D`.
- A **context** is one body. Contexts are flat: iterating over every context is iterating over the pool.
- A body used from several places is one context; its rows come from every invocation, whoever calls it.
- The same subterm in a different context has a different column.

### Capturing at runtime

Capturing is not done in the syntax. A value a body needs from outside is passed in, at runtime, by partial
application:

```
model(k, xs) = fold(partial(&B, k), 0, xs)
B(k, acc, x) = acc + x * k
```

`partial(&B, k)` returns a function value holding `k`. `fold` calls it with `(acc, x)`, and `B` runs on `(k, acc, x)`.

- A function value made at runtime holds only what it received as inputs, and it reaches the place it is used only by
  being passed along edges. So it occupies a column wherever it goes, and every cut sees it: nothing it depends on is
  hidden from a cut.
- Each invocation makes its own function value, and function values never count as the same, so values made from
  different `k` never collide in a seen tuple.

**A cut may take functions as inputs.** Its replacement calls them, and its outputs are compared as canonical values.
Take a cut between the producer of a function value `f` (the `partial` above) and its consumer:

```
fold(f, 0, xs)
```

with inputs `f` and `xs`. Suppose every `xs` that reaches it has exactly one element. Then it can be replaced by:

```
apply(f, 0, head(xs))
```

The check runs the replacement on each seen tuple: it calls that tuple's recorded `f` once and compares the result with
what `fold` produced. Both are integers, so they can be compared. The replacement is not true in general, only on what
reaches the cut, which is all the rule asks. The check never compares two functions: it only uses them.

**A cut that produces a function may never be replaced.** Its outputs are function values, and checking a replacement
would mean comparing functions, which cannot be done.

### Invocations

What evaluation leaves behind is the **invocation tree**.

- An **invocation** is one call of a context (a body) on one row of arguments. It holds those arguments, the output
  of every position of the body on that row, and, for each call position, the invocation that call made: its
  **subcalls**. A context's **rows** are its invocations.
- Everything in an invocation is keyed by position, never by node, so an interned node at two positions has two
  outputs and, if it calls a body, two subcalls. Interning saves memory and changes nothing here.
- An invocation owns its subcalls, so the invocations form a tree. Its roots are the model's invocations, one per row
  of `D`.
- There are no separate columns: a position's column is its output across its context's invocations. A position's
  inputs on a row are its children's outputs in the same invocation, so every row is complete on its own and nothing
  has to line up across invocations.
- Invocations are not deduplicated: two calls with equal arguments are two invocations. Deduplication would save work
  in small domains, and may come later as an optimization; it changes no row.
- **Argument unwinding.** A replacement removes the outputs and subcalls of the positions it replaces, in every
  invocation of its context. Destroying a subcall destroys everything it called, and every invocation destroyed leaves
  its context's rows, so its cuts see fewer tuples: always sound.
- The **invocation registry** knows every live invocation of each context, wherever it sits in the tree: a body used
  from many places has rows under all of them. An invocation leaves the registry when it is destroyed.
- **Checks use a scratch registry.** Checking a candidate makes invocations of every body it calls. Those rows must
  never be read as real, so checks evaluate against a scratch registry. A rejected candidate's invocations are
  dropped; an accepted candidate's are imported by the main registry, so nothing is evaluated twice. So the main
  registry never holds a row of an unaccepted candidate, by construction.
- **Checks run on full rows.** A cut's seen inputs are not deduplicated for a check: row `i` comes from invocation `i`
  of the cut's context, so each result is imported under the invocation it came from, with no copies.
- A context has its own row count, unrelated to its caller's: more (a body run per element by `map` or `fold`), fewer,
  or none.
- The seen inputs of any cut are read invocation by invocation: on each, the outputs at its frontier positions, and,
  if it contains a leaf, the invocation's arguments; its output is the output at its root position there.

### Branches

Two ways to write if-then-else are both available:

- **Eager**: both arms are evaluated and one result is taken. Both arms have the same rows.
- **Lazy**: the arms are function values, and the condition chooses which one is run. Each arm is its own context.

An arm that is never run has no rows: its seen set is empty.

### Cuts and contexts

- A cut never spans contexts. All of its frontier must be seen simultaneously, in one invocation.
- A cut lies within one body's syntax. A call is an atom: a cut never descends into the body it calls.
- A cut may contain a call to a body. So a whole body's use can be removed, e.g. a `fold` replaced with something else.
- A finer rewrite inside a body is a cut in that body's context.
- The arguments of a call stay in the caller's context. To keep them, leave them alone, and rewrite the call whole or
  step inside the body.

### Evaluation

The generic rule, in the core. Running a body on arguments makes an invocation and evaluates its root position:

1. Evaluate the children (the arguments), recursively, on the C++ stack.
2. Evaluate the current node on the results. A param reads the invocation's argument. A primitive's callable is run,
   and is opaque. A call to a body makes a new invocation of it on the argument values, kept as a subcall at this
   position; its output is that invocation's root output.
3. Keep the output in the invocation, at this position.

- Each position is evaluated on its own, so a subterm repeated within one body is evaluated once per position.

- The core expects every function to terminate. It has no concept of budgets.

## Core and domains

**The core is domain-free.** It owns:

- values, the type table, function definitions, nodes, the function pool, `eval`, the printer and the cost
  measure;
- evaluation, and the invocation tree it leaves behind;
- cuts: enumerating bounded cuts and reading their seen inputs;
- the rule: wiring and the check `t ≡ j (mod I_j)`, with extension as the fast path;
- the lookup synthesizer, the enumerator (the floor), and the search over replacements.

**A domain supplies:**

- **Primitives**: function definitions, usually typed C++ functions erased to the value signature. Primitives exist
  only for very common concepts (`reverse` on lists); everything else is built from them.
- **Types**, each with its `type`: equality, hash, printer. Value equality is only meaningful when values are
  canonical: `2/4` and `1/2` must compare equal, sets need an order. Values that are not finite data need a finite
  observation: an infinite sequence is compared on a prefix. Function values are not canonical and are never compared.
- **Laws** of its primitives, including the definitional ones (unfold a primitive into its definition, fold a
  definition back into the primitive), and normal forms, which make syntactically different but equal terms one term
  so more matches are found.
- **Synthesizers**, registered by the type signature of the cuts they fit (`int → int`, `bool^k → bool`,
  `(list, int) → int`), and **deterministic inverses** for eager decomposition.
- **Cheap filters**: necessary conditions (a modular fingerprint, a degree from finite differences) that reject a
  candidate before evaluation.

Domains never name each other. They meet through types and through the one fitting service: a fold synthesizer for
`list → int` derives the step's `(int, int) → int` seen inputs and asks the service, which may hand them to
interpolation.

## Vocabulary

The setting is the one logic synthesis works in (cut-based resynthesis), and its terms carry over:

| Here | Logic synthesis | Meaning |
|---|---|---|
| cut | cut, window | a connected set of nodes, the edges it severs its inputs |
| position | — | a path of child indices from a body's root; cuts are named by positions |
| seen inputs `I_j` | care set | the input tuples that reach the cut |
| `t ≡ j (mod I_j)` | equivalence up to satisfiability don't-cares | agreement on the care set |
| — | observability don't-cares | tuples whose output never reaches the root; not used yet |
| bounded cuts | k-feasible cuts | at most k inputs |

See `docs/open-questions.md` for what is not decided.
