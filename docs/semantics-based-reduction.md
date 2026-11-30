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
- The start state is the data itself as a lookup table: a closed expression that fits `D` by construction, and is
  large. Reduction shrinks it.

Soundness is preserved by induction: the start state fits `D`, and every rewrite keeps the outputs on `D` unchanged.

## Cuts and seen inputs

The model is a nested tree of `node`s (see "Representation"). Evaluating it on every input in `D` sends values
along its edges.

- A **cut** is a connected fragment within one context. The edges entering it are its **inputs**; the edge leaving it
  is its output: a node together with a frontier of descendants where it stops, those descendants taken out as inputs.
- The **seen inputs** `I_j` of a cut `j` are the distinct tuples of values that arrive on `j`'s inputs while the root
  is evaluated on `D`. With each tuple comes the output `j` produced for it. A cut in a child context can see more
  tuples than `D` has rows: a cut inside the body a `map` runs sees one tuple per element.
- The **root** is a cut whose seen inputs are the inputs of `D`, and whose outputs are the labels. Fitting the data is
  the rule below applied at the root.

A cut's term (its symbolic definition) is a function of its inputs and is the same wherever it appears. Its seen
inputs belong to its position: they depend on the context, and change when the tree around it is rewritten.

## The rule

There are at least two kinds of rewrite: the cut-based rule below, within one context, and rewrites that need no
cuts. Those can be domain-free, like the laws that move computation between contexts ("Laws between contexts"), or
domain-specific.

> **A cut `t` can replace a cut `j` iff `t ≡ j (mod I_j)`**: there is a wiring `w` of `t`'s inputs to `j`'s input
> edges such that `(t ∘ w)` produces, on every tuple in `I_j`, the output `j` produced there.

- **`t` is checked by evaluating it on demand**, on the tuples of `I_j`. Nothing about `t` is stored in advance.
- **The wiring** maps each of `t`'s inputs to one of `j`'s input edges. `t` may ignore edges, and may read one edge
  twice. It may not read anything that is not one of `j`'s inputs: that would be a different, larger cut. When `t` is
  proposed for `j` (by a synthesizer, or by enumerating over `j`'s input types) the wiring is given. When `t` is
  another cut of the same expression, finding the wiring is part of the check.
- **Why it is sound.** `t` reproduces `j`'s outputs on everything that reaches `j`, so every value outside `j` is
  unchanged, and the root still fits `D`.
- **Laws within one context are the same rule.** A law (`x + 0 → x`, reverses cancelling) is a replacement that
  agrees on every input, so it agrees on `I_j` whatever `I_j` is. A law may skip the check; that is an optimization,
  not a second kind of rule.

### Laws between contexts

A cut never crosses a context, so the rule only rewrites within one. Some rewrites change which context a node lives
in: inlining a body, lifting a subterm that reads only captured variables out of a body, floating a `let`, fusing two
`map`s into one body. These are laws: they hold on every input, so they need no cuts and no seen inputs. They are
rewrites of a kind other than the rule. They are domain-free; whether they live in the core or in a
module off the core is not decided.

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
- **Input count.** `t` may have fewer inputs than `j` has edges. Using fewer inputs is often exactly the
  simplification.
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
   no enumerator finds `37#0^2 - 1205`, and interpolation finds it at once. Beyond constants a synthesizer is a speedup
   for a shape enumeration would eventually reach.

### Eager detectors

A detector that recognizes a hard shape resolves its unknowns **internally** and emits only a finished term, or
nothing. To propose a `fold` whose function is a body `BODY`, it derives the step's input/output pairs and fits `BODY` on them as
an ordinary call (to a synthesizer, the enumerator, or the same fitting service recursively, under a budget). If no
body comes back, it does not fire.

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

### Values

- Values are `expr`: closed, interned, canonical. Value equality is pointer equality.
- Values are never functions. Function values would never appear in data as canonical.

### The model: `node`

The model is a separate, nested tree type, `node`. `expr` is left alone and used for values.

- Every `node` has a **head** and **arguments**. The arguments are its children.
- The head is either a **functor id** (the base case) or **another `node`, a body**. A body head is implicitly a
  lambda binder: it brings one more variable into scope.
- Nested binders are a chain in the head slot, each link bringing in one variable.
- Application is implicit: a node's children are what its head is applied to. There is no apply node.
- A node with a body head and no arguments is a function, e.g. `fold`'s function argument. `fold` binds two variables
  (accumulator and current element), so its function goes in two levels.
- A node with a body head and arguments is allowed. Compression will produce it. Which part of the system produces it
  is not decided; possibly the core, since it is not domain-specific.
- `lam` goes away: it is only syntax. A `lam` node in an `expr` tree has no evaluative inputs.
- Variables are, probably, a reserved functor id carrying a de Bruijn index.

### Contexts

- A **context** is one tree: the nodes reached without ever descending into a head.
- A body in a head is a **child context**.
- The same subterm in a different context is a different node, with a different seen input set.

### Columns

- Every node has an **output column**: one row each time it is evaluated, holding the value it evaluated to.
- There are no input columns. A node's inputs on a row are its children's outputs on that row.
- A nullary node (a variable, a constant such as `true`) has no inputs, but still gains a row each time it is
  evaluated. A constant's rows all hold the same value; since values are interned, that costs one pointer per row.
- Within a context, every node has the same number of rows, one per activation of that context. This includes nodes
  that read a parameter bound by an outer binder.
- A child context has its own row count, unrelated to its parent's: more (a body run per element by `map` or `fold`),
  fewer, or none.
- The seen inputs of any cut are the output columns of the nodes just beneath it, across its cut edges, read row by
  row; its outputs are its root's output column. This works because columns are aligned within a context.
- The model is evaluated one data point at a time. At any moment there is a current value for every node in the
  current context and its ancestor contexts. When a child activation reads a captured parameter, a row is added to
  that node's column with its current value. No links between contexts and no column copying.
- Leaning towards storing columns inside `node`, with values (`expr`) never having columns.
- A column holds as many entries as its node was evaluated, so memory grows linearly with evaluation work. If that work
  were intractable, evaluation would fail before columns did.
- **Row deduplication (not decided).** After an activation, a row identical across every node of the context could be
  left out, since it adds no seen tuple to any cut; child activations from it repeat their rows too. It is weaker than
  the per-cut deduplication done when reading seen inputs, and changes no semantics, so it can come later or not at
  all.

### Branches

Two ways to write if-then-else are both available:

- **Eager**: both arms are evaluated and one result is taken. Both arms have the same rows.
- **Lazy**: the condition chooses which arm, a child function, is run. Each arm is a child context.

An arm that is never run has no rows: its seen set is empty.

### Cuts and contexts

- A cut never spans contexts. All of its frontier must be seen simultaneously, in one activation.
- A cut never descends into a head. With the nested tree, a cut crossing contexts cannot be formed.
- A cut may contain a body-headed node whole. So a whole body can be removed, e.g. a `fold` replaced with something
  else.
- A finer rewrite inside a body is a cut in the child context.
- The arguments of an application stay in the parent context. To keep them, leave them alone, and rewrite the head
  whole or step inside it.

### Evaluation

- The core provides `evaluate()`. A domain's evaluator uses it to activate and evaluate a body, which records the
  columns.
- The core expects every function to terminate. It has no concept of budgets.

## Core and domains

**The core is domain-free.** It owns:

- values (`expr`: closed, hash-consed), the model (`node`), symbols, the printer and the cost measure;
- evaluation (`evaluate()`), and tracing: a column at every node, one row per activation of its context;
- cuts: enumerating bounded cuts and reading their seen inputs;
- the rule: wiring and the check `t ≡ j (mod I_j)`, with extension as the fast path;
- the enumerator (the floor), and the search over replacements.

**A domain supplies:**

- **Primitives**: functors and what they compute. A primitive is a named definition over a small kernel (`fold`,
  `rec`, literals) with an optional native evaluator for speed. Primitives exist only for very common
  concepts (`reverse` on lists); everything else is built from them.
- **Canonical values.** Value equality is only domain-free when values are canonical: `2/4` and `1/2` must compare
  equal, sets need an order. Values that are not finite data need a finite observation: an infinite sequence is
  compared on a prefix. Values are never functions.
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
| cut | cut, window | a connected fragment, its input edges its inputs |
| seen inputs `I_j` | care set | the input tuples that reach the cut |
| `t ≡ j (mod I_j)` | equivalence up to satisfiability don't-cares | agreement on the care set |
| — | observability don't-cares | tuples whose output never reaches the root; not used yet |
| bounded cuts | k-feasible cuts | at most k inputs |

See `docs/open-questions.md` for what is not decided.
