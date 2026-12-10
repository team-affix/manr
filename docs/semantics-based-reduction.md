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
- The start state is **synthesis on `D`**: the injected synthesizers are handed the data alone, and each model they
  propose is traced and reduced; the smallest is kept. There is no separate start path. With the default module's
  lookup among them, one is the **lookup piecewise**, which always succeeds: `D` as a `case` on the input that splits
  the rows into the fewest groups, each arm a helper over the same arguments, built the same way from its own rows,
  down to constants. It is closed, fits `D` by construction, and is large. Reduction shrinks it.
- The `case` is lazy: its arms are function values, and only the chosen arm is applied. So each arm is its own
  context and sees only its routed rows. Root synthesis is no special step: it is the cut of the whole piecewise. A
  cut of one arm is synthesis on a subset of `D`; once helpers exist, a cut inside one reduces that helper's syntax.
  **Cut replacement is the one move**, and it decomposes the problem because equivalence is local.

Soundness is preserved by induction: the start state fits `D`, and every rewrite keeps the outputs on `D` unchanged.

## Cuts and seen inputs

The model is an expression, one of a flat set of pure function expressions (see "Representation"). Evaluating it on
every input in `D` sends values along its edges.

- A **cut** is a connected set of nodes within one context. The edge leaving it is its output. Its **inputs** are the
  edges it severs, and only those: the edges from its nodes to children outside it, and the implicit edges below.
- **Every leaf takes all of the context's arguments as implicit inputs.** A param picks one of them; a constant ignores
  them all. Arguments are external to the context, so these edges are not written in the syntax, but a cut that contains
  a leaf severs them. Its inputs then include every argument of the context, each once however many leaves it contains.
  So the cut `4` in an expression with param `x` has input `x`, and may be replaced by `x * x`; the cut `x` may be
  replaced by another param.
- The **seen inputs** `I_j` of a cut `j` are the distinct tuples of values that arrive on `j`'s inputs while the root
  is evaluated on `D`. With each tuple comes the output `j` produced for it. A cut in another expression can see more
  tuples than `D` has rows: a cut inside the expression a `map` runs sees one tuple per element.
- The **root** is the cut of the whole model. It contains leaves, so its inputs are the model's arguments: its seen
  inputs are the inputs of `D`, and its outputs are the labels. Fitting the data is the rule below applied at the root.
- A cut names **nodes** by their IDs. Every node has its own ID, unique across all expressions and never reused. A cut
  is its **root** (a node inside it, whose output is the cut's output) and its **frontier** (the nodes just below its
  severed edges, outside it, one input each, read left to right).
- An expression is a tree: every node has one parent, so a cut has one output. Nothing is shared between two places in
  an expression; the same subterm twice is two nodes, and either can be cut, or replaced, alone.

A cut's term (its symbolic definition) is a function of its inputs and is the same wherever it appears. Its seen
inputs belong to where it sits: they depend on the context, and change when the tree around it is rewritten.

## The rule

There are at least two kinds of rewrite: the cut-based rule below, within one context, and rewrites that need no
cuts. Those can be domain-free, like the laws that move computation between contexts ("Laws between contexts"), or
domain-specific.

> **A term `t` can replace a cut `j` iff `t ≡ j (mod I_j)`**: there is a wiring `w` of `t`'s inputs to `j`'s inputs
> such that `(t ∘ w)` produces, on every tuple in `I_j`, the output `j` produced there.

- **`t` need not be a cut.** It is any term: a cut taken from this expression or another, a primitive, or a term a
  synthesizer builds from `j`'s seen inputs and the outputs it must produce on them. It does not have to appear
  anywhere already.
- **`t` is a function definition**, the **candidate**: it takes `j`'s inputs in order (the edges left to right, then, if
  `j` holds a leaf, every argument of the expression) and returns `j`'s output. It may ignore some and read one twice.
- **`t` is checked by calling it**, on what `j` saw in every row. Nothing about `t` is stored in advance.
- **The replacement** is in two steps. First the nodes of `j` are replaced by one call to the candidate over `j`'s
  inputs. Then, as a law, the call is inlined ("Laws between contexts"), which leaves the candidate's syntax where `j`
  was.
- **Cleanup.** An input the candidate does not read is removed when the call is inlined. This is not part of the
  rule: each subtree has one owner, it fed only `j`, and it is pure, so removing it changes no other value.
- **Why it is sound.** `t` reproduces `j`'s outputs on everything that reaches `j`, so every value outside `j` is
  unchanged, and the root still fits `D`.
- **Laws within one context are the same rule.** A law (`x + 0 → x`, reverses cancelling) is a replacement that
  agrees on every input, so it agrees on `I_j` whatever `I_j` is. A law may skip the check; that is an optimization,
  not a second kind of rule.

### Laws between contexts

A cut never crosses a context, so the rule only rewrites within one. Some rewrites change which context a node lives
in. These are laws: they hold on every input, so they need no check and no evaluation. They are rewrites of a kind
other than the rule, and domain-free. The core has two, mirror images of each other:

- **Inlining a call** to an expression's definition: copies of the callee's nodes take the call's place, each param
  replaced by its argument. An argument no param reads is removed. A param read more than once needs its argument more
  than once: a read of one of the caller's own arguments is duplicated, a computation never is, so such a call is not
  inlined.
- **Extracting a cut** into a helper: the cut's nodes move into a new expression whose params are the cut's inputs, and
  a call to it takes the cut's place.

Both move records between evaluations as they move nodes between expressions ("Evaluations and the trace"), so the trace
stays exact. Others (floating a `let`, fusing two `map`s) are not built.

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
  When `t` is an existing cut shared as a helper, the call and the `let` are paid once and the duplicated expression is
  saved.
- **Input count.** `t` may read fewer inputs than `j` has. Dropping an input, and with it the subtree that fed it, is
  often exactly the simplification.
- **Disjoint cuts commute.** A replacement at `j` leaves every value outside `j` unchanged, so every other cut's seen
  inputs and outputs stay as they were. Replacements at disjoint cuts can be checked against one trace and applied
  together.
- **Nested cuts.** Replacing an inner cut leaves the outer cut's function on its seen inputs unchanged.
- **Overlapping cuts** that are not nested share nodes. Replacing one changes the other's interior, so the other must
  be checked again. Its seen inputs are still valid; its term and its cost are not.
- **Incremental tracing.** A replacement at `j` evaluates the candidate on `j`'s rows and nothing else.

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

Because cuts are local, the terms a cut needs are usually small, and enumeration up to a few nodes is cheap: the
enumerated bank (size 7, a few thousand terms, cached per set of inputs) is shared by every generic composer. The
composers in the Richter solver:

- **Piecewise** (divide and conquer). A condition from the bank, or a threshold `less(t, c)` on a small bank term
  with `c` from the data, splits the rows; each side is fitted on its own rows by the leaf synthesizers or a bank
  term, or split again, a few levels deep. Sides neither leaf fits are followed too, ranked by how many rows one small
  term already gives. This finds clamps, maxima, medians, tax brackets and region-wise polynomials.
- **Combination.** `c0 + Σ ci·fi` over bank features, coefficients solved exactly: `2·max(a, b) + 1`.
- **Inverse.** `outer(inner)` for an outer with a known inverse (reverse, negate): the outputs are mapped back and the
  inner is fitted on them.
- **Sum over a list.** `fold(add, c, map(g, xs))`: the values of `g` on the elements seen are the unknowns of a linear
  system, then `g` is fitted on them (by piecewise, say), so a conditional step need not be enumerated.
- **Enumerated sum over a list.** The same shape with `g` the smallest term of an element bank (one integer input, so
  larger: up to 9 nodes) for which every row's output is the sum plus one constant.
- **Enumerated sum over a list term.** The list summed is itself a bank term (an input, `reverse(x)`, `tail(x)`,
  `zip_with(subtract, tail(x), x)`: the smallest first), so `Σ (x[i+1] − x[i])²` is a sum over a list of steps.
- **Zip.** `zip_with(f, xs, ys)` for a list output, with `xs` and `ys` small list terms whose shorter length every
  output has, and `f` the smallest term of two integers on the pairs in the same place: the pairs are `f`'s rows.
- References to small definitions are bank terms, so `fold(add, length(xs), xs)` is enumerated.

**Algorithms.** The list domain is a vocabulary of serial steps: `reverse`, `sort`, `head`, `last`, `tail`,
`maximum`, `minimum`, `take`, `drop`, `append`, `cons`, `map`, `fold`, `zip_with`, `filter`; each is total (the empty
list gives 0 or the empty list). Functions passed to the higher-order ones are **function terms**: the function
enumerator enumerates small bodies over a function type's probe rows (every combination of a few probe values per
parameter), keeps one body per behaviour on the probes, makes each a definition, and hands them to the bank as
references. A reference costs one node plus its body's nodes. So `fold(add, 0, take(2, reverse(sort(x))))`, the sum of
the two largest, is a term of the bank, reached by composing steps, not by splitting the data.

**The complete layer.** Everything above is the fast layer: local and greedy, it may stop at a model that is not the
smallest. After it, the model solver asks the complete layer: an exhaustive bottom-up enumeration of the whole model
at the root, up to a size and a term budget, with observational equivalence on the data. If it finds a model that
reproduces the data and is smaller than the reduced one, that model is traced and reduced in turn and returned. Within
its budget the complete layer finds the smallest model whose subterms are told apart by the data; observational
equivalence prunes only terms equal on every example, so no smaller fitting model is lost. Raising the size, the term
budget and the function terms' probes and body size makes the guarantee reach any model the primitives express: the
system is complete in the limit, and the fast layer decides how quickly it gets there.

The complete layer is several exhaustive searches, and the smallest model any of them finds wins:

- **Expression search.** Every primitive, up to a small size: straight-line formulas and list pipelines.
- **Program search.** Loops. The loop domain's `until(done, step, state)` (a while loop) and `iterate(count, step,
  state)` (a counted loop) carry a state, a pair of integers, from one step to the next. At the top of a program only
  composition is enumerated (`pair`, `first`, `second`, `until`, `iterate`, the inputs, 0 and 1); every computation
  lives in a loop function, a body over the state enumerated on its own by the function enumerator on probe pairs.
  Programs are enumerated by their true size, loop bodies included, so the arithmetic that would explode at the top
  is bounded inside the bodies, and the search reaches programs of twenty nodes. From examples alone it finds
  Euclid's algorithm, `first(until(less(second, 1), pair(second, mod(first, second)), pair(a, b)))`, iterative
  Fibonacci and exponentiation by repeated multiplication, and they generalize far past the inputs shown. Its budget
  (the largest loop body and program) is a parameter: the default finds programs of nineteen nodes in seconds, and a
  deep run of loop bodies of eleven and programs of twenty-two takes minutes.

A product past a size limit is refused like a step budget run out, so a loop that squares cannot build numbers no
step budget bounds.

Those composers are speedups. The core reaches the same models with no domain synthesizer beyond constants, by laws
on the start state itself, a table of `case`s (one per input, nested). Each is a cut replacement checked by the one
rule, proposed for a cut that is a whole table:

- **Share.** A term that gives the outputs of several leaves replaces them all with one helper; the terms are the bank
  and the candidates proposed for each two neighbouring leaves (where affine constants come from). Arms no row reaches,
  or whose helper is the default's, are dropped.
- **Rekey.** Leaves sharing helpers are grouped, and the smallest bank term or threshold whose value tells the groups
  apart keys one flat case: `case(less(x, 5), false, f, g)`.
- **Split.** A condition whose one side a single helper fits becomes a case between that helper and the rest of the
  table, which is rewritten later in its own right.
- **Choose** (boolean domain). A case with one key becomes `if(cond, a, b)`.

- **Lift** (list domain). A table on a list becomes `map(g, xs)` or `fold(add, c, map(g, xs))`, with `g` fitted on the
  elements by the same candidates, or a lookup on them that these laws then reduce. A sum is also tried with `g` the
  smallest enumerated element term that every row agrees on, which needs no more lists than elements.

- **Recurse.** A table on a value of a recursive type becomes `fold(step, base, x)`, one step per level over the
  value's split, which the domain gives: a tree node into its integer and its two subtrees (`fold`), a list into its
  head and tail (`foldr`), a count n into n and n − 1 (`recur`). The core draws the cut; the step is a cut of its own,
  and its rows are the inputs it is seen to take while the data is folded: a value whose children's outputs are known
  gives a row, and a value that is no row takes its output from a row already seen with the same inputs, until no row
  is added. The step is keyed on all its arguments, then on the fewest that still give one output per key; on each it
  is a candidate on its rows or else their table, which the case laws then reduce. A step that only calls a primitive
  is that primitive. Factorial is `recur(multiply, 1, n)`, a countdown `recur(cons, [], n)`, an alternating sum
  `foldr(subtract, 0, xs)`, a tree's depth `fold(add(1, max(l, r)), 0, t)`, its mirror `fold(node(v, r, l), ., t)` and
  its in-order walk `fold(append(l, cons(v, r)), [], t)`. The function's other arguments are the fold's context: the
  step may take them first, handed over by partial application, and the base is the one output of the rows whose value
  does not split or a context argument they all pass through. With context the step is fitted only when the data shows
  it at least once per context. Power is `recur(partial(multiply(x0, x2), x0), 1, x1)`. A number also splits into its
  last digit and its other digits, in base 2 (`fold_bits`) and 10 (`fold_digits`): a digit sum is `fold_digits(add, 0,
  n)`, a popcount `fold_bits(add, 0, n)`. When the data shows no step (random lists are seldom each other's tails), the
  step is not searched: it is solved by a nested solver, a lookup table on its rows reduced by cut replacement. A value
  one split deep folds its children to the base, so its row shows the step's inputs and output at once; deeper, each
  child is folded by the step of the depth before, and the step is solved again where it no longer gives the outputs.
  The in-between values a fold hides can also be read through a combiner of the result type (add, max, min, multiply;
  or, and): the step is taken to be `combiner(e(c..., f..., base...), combiner(children...))`, and each row's unknown
  elements `e` are tried on every value of the result type (of a type with many, the values the outputs take), an
  element being forced when every assignment folding to the row's output agrees on it; the element is solved on the
  forced rows, and the step so built is solved again on every row. The smallest step folding every row is kept; failing
  that, the whole folded value is context too, with no combiner. A step is solved only on arguments of types the solver
  names (numbers and truth values): a nested solve on rows of lists costs minutes. Membership is
  `foldr(partial(or(x2, equal(x0, x1)), x0), false, xs)`, Horner's rule
  `foldr(partial(add(x1, multiply(x0, x2)), x0), 0, cs)`.
- **Remember** (lists and counts). A recurrence on the two outputs before, f(n) = g(n, f(n − 1), f(n − 2)), is no
  fold of f, but it is one of F(n) = pair(f(n), f(n − 1)): F's rows are read off f's (the value that does not split is
  paired with an unknown, tried as each of the first outputs seen) and the recursion cut fits F, with `first(F)`
  proposed. A step over pairs is fitted part by part (**Pair**): each pair input is read as its two parts, and each
  part of a pair output is a cut of its own. Fibonacci is `first(recur(pair(add(first(p), second(p)), first(p)),
  (0, 1), n))`.
- **Loop.** A function of two arguments of one type becomes a while loop over their pair, `out(until(done, step,
  pair(x0, x1)))`. The step's two parts are small enumerated terms over the pair's parts, smallest first; each step is
  followed from every row's pair, and the loop must stop at the last state whose part is the row's output (or else
  the first): the states before it are the rows of `done` giving false, and it the row giving true, so the test is a
  cut of its own. Euclid's gcd is `first(until(less(second(p), 1), pair(second(p), mod(first(p), second(p))),
  pair(x0, x1)))`.
- **Filter** (list domain). A table whose every output keeps some of a list's elements in order becomes
  `filter(p, xs)`, with the test `p` a cut whose rows are the elements and whether each is kept.
- **Decompose.** A cut is redrawn at an intermediate value: a small bank term `g` over the cut's inputs whose value
  decides every row's output (rows on which it agrees give one output). The cut above `g` sees only `g`'s values, so
  whatever agrees with the outputs there replaces it, by the one rule: a constant candidate, or one of a library of
  small one-parameter functions (enumerated per type on probe values), or two of them chained, `h2(h1(g))`, when
  `h1` still decides the outputs, or a cut drawn above `g` at a list's elements (a filter's test, a map's function).
  The smallest `h(g)` is proposed. A dot product is `fold(add, 0, zip_with(multiply, x0, x1))`: `g` is the zip, `h`
  the library's sum. The positives in descending order are `filter(less(0, x), reverse(sort(xs)))`: `g` sorts, and a
  filter cut above it finds the test.

The core runtime (`richter_core_runtime`) searches with only these and the simple candidates of the default and
recursion modules: constants (a constant, and affine interpolation), projections, the enumerated terms,
decomposition, recursion, memory and loops. Conditionals come
from the laws alone; no composer (piecewise, combination, inverse over composers) is used, and there is no complete
layer, so whatever it finds is found by cut replacement. The eager and greedy runtimes add every composer and the
complete layer. The candidate collector and the start collector are picked by the manifest's chooser, so the same
manifest makes both.

**Reduction and synthesis are decoupled.** Finding a cut to replace needs no synthesis. Finding what to replace it with
needs no cuts. The seam between them is a small data set: rows of input values with the output each must give. Each row
carries the cut's inputs, explicit and implicit, read on the same row. Reduction produces it from the trace; every
source above consumes it and returns a term that reproduces it, or nothing. `D` itself has the same shape, so a
synthesizer cannot tell whether it is fitting the root or a cut deep inside an expression. Each synthesizer is tested in
isolation: given rows, assert the term it returns.

### Eager detectors

A detector that recognizes a hard shape resolves its unknowns **internally** and emits only a finished term, or nothing.
To propose a `fold` whose function is an expression `STEP`, it derives the step's input/output pairs and fits `STEP` on
them as an ordinary call (to a synthesizer, the enumerator, or the same fitting service recursively, under a budget). If
no expression comes back, it does not fire.

- An unknown lives only inside the detector's own computation and never enters a search state.
- A detector decomposes only where the inverse is deterministic: one concrete sub-data set per point. When an operator
  cannot be inverted to concrete values, no detector decomposes through it.
- Coupled unknowns are solved jointly by one detector (a linear fit solves every coefficient at once), never by
  constraints passed between rules.

### Why holes are not needed

Free variables existed to put off a choice: a rule that produced a subterm could not know that a later rule needed a
specific value somewhere inside it, so it left a hole for the later rule to fill. With matching modulo the seen
inputs, the later rule does not need the value to be there syntactically. It asks whether the cut behaves like
the value it needs on what reaches it, and if so replaces it and fires. The choice is verified, not deferred.

The freedom holes gave comes back as semantics: a cut no data reaches agrees with anything, and a cut
reached by few tuples is weakly constrained. "Don't care" is measured by what reaches a cut, not declared.

What this gives up: expression-level existentials (`(?0 + 1)^2 - ?0^2` reducing to `1` by choosing `?0`), data with
unknown inputs, and unknowns coupled across distant positions handled by different rules. Unknown outputs cost
nothing: a point with an unknown output constrains nothing, so it is dropped.

## Representation

There are two spaces, kept separate:

- **Syntax**: the model, written as trees of nodes. It is static while the model is evaluated.
- **Values**: what flows along the edges at runtime, and what evaluations hold.

Nothing converts syntax to a value. There is no `quote`: quoted nodes would sit in a context without being evaluated
there, and every node of a context must have an output in each of its evaluations. Data never contains functions.

### Values

- A **value** is a payload of any C++ type, and nothing else. It does not carry its type.
- A **type** is an interned value of our own, one of two things:
  - a **base type**: a C++ type, named by its `std::type_index`. A domain that wants a type of its own (a multiset
    beside a list) makes a C++ type of its own, so two types never share a key.
  - a **function type**: parameter types and a return type, themselves types. A function value is typed by the
    signature of what it references, never by its C++ type, which every function value shares.
- Types are built bottom-up from types that already exist, so no type contains itself: there are no recursive types.
- Signatures hold only interned types, so fitting functions together compares pointers and nothing else.
- Each base type has one **equality**, made by the domain that defines the type.
  They live in one **equality table**, keyed by `std::type_index`, and are only ever found there.
  A type is inserted once. Function types have none, since function values are never compared.
- Every node has one type: what its definition returns, its param's type in its expression, or, for a reference, its
  definition's function type.
- Values are copied at every call and into every record, so a type's values must be cheap to copy.
- Two values of the same type are equal when the type's equality says so. The core only ever calls that
  equality.
- Canonical forms are the type's own business: a rational type stores itself normalized, so `2/4` equals `1/2`.
  Interning, for pointer-fast equality (strings, trees), is an efficiency choice left to the domain's type.
- Equality is needed when a candidate's outputs are compared with the recorded ones. A hash joins the equality
  when something deduplicates rows; nothing does yet.

### Function values

- A **function value** is a definition and the arguments captured so far. It is made at runtime, keeps its definition
  alive, and never contains syntax.
- A **reference** node names a definition and evaluates to its function value, with nothing captured.
- **Partial application** is an ordinary primitive on values: it takes a function value and a value, and returns a new
  function value that holds that value. This is how a function captures at runtime (see "Capturing at runtime").
- **Applying** a function value runs its definition on the captured arguments followed by the rest. A primitive that
  receives a function value (`map`, `fold`) applies it, passing on the record and the step counter it was handed, so
  the steps and evaluations of the application belong to the primitive's own call.
- **Function values are not canonical.** Two function values are never compared directly, and never count as the same.
  A function can only be compared by what it does when it is used: the canonical values it produces.

### Definitions

Everything a call or a reference names is a **function definition**: a name, a function type, a **callable** and,
unless it is a primitive, the **expression** that defines it. Every definition runs the same way, by its callable; the
evaluator never asks which kind it is.

- A **primitive**'s callable is the domain's own. A typed C++ function is wrapped by type erasure: the wrapper unwraps
  the argument values into C++ types, calls the function, and wraps the result back into a value.
- An **expression**'s callable evaluates the expression on the arguments. The definition's type is read off the
  expression, so the two cannot disagree.
- Every callable is charged one step per call ("The step budget"), in one place.
- A definition is held by what names it: nodes, function values, and, for primitives, the module that made them. It
  goes when nothing names it. Its address is its identity: there are no ids and no central registry, so modules
  cannot collide.
- **Signatures are monomorphic.** Every type is an exact type, so fitting functions together is an equality test,
  never type inference. A primitive that works over many types (`if`, `apply`, `fold`, `partial`) is written once as a
  C++ template and expanded at compile time into one definition per type. The runtime stays simple; the binary grows.
- A **literal** is a nullary primitive that holds its value: `37` is a definition named `37` that returns 37.
  Synthesizers create literals on demand.
- No definition uses inheritance.

### Syntax

A **node** is one piece of syntax, one of three things:

- A **param**: an index, no children. In an expression with `n` parameters, params are `0 … n−1`, filled by the
  arguments at the call site.
- A **call**: a definition, and the argument nodes as children.
- A **reference**: a definition, no children.

- Printing reads the definition's name. A law matches a primitive by comparing the definition's address with the one
  its module holds.
- Calls are not curried: `fold` runs its function on two inputs at once.
- Expressions are not contracted. Two expressions with the same syntax stay two definitions, and one expression can
  be used from many places.
- A call to an expression's definition with arguments is a `let`.

### Expressions and contexts

- An **expression** is the syntax of one function: the types of its parameters and a tree of nodes. Its address is
  the function's identity. A node's parent is not stored: it is the one node that lists it as a child.
- Expressions are flat: none is defined inside another. **Every expression is pure**: it reads only its own params.
  Syntax has no captures.
- **No expression reaches itself** through calls and references: there is no recursion in syntax. A candidate that
  reaches the cut's expression is refused, since it would make a cycle. An expression can still run inside itself at
  runtime, through a function value it is handed.
- A definition holds its expression, for work on syntax (following a call into its callee).
- The **model** is an expression. Its params are the inputs of `D`.
- A **context** is one expression. An expression used from several places is one context; its rows come from every
  evaluation, whoever calls it.
- There is one live state, changed in place. How a search keeps or undoes states is not decided.

### Capturing at runtime

Capturing is not done in the syntax. A value an expression needs from outside is passed in, at runtime, by partial
application:

```
model(k, xs) = fold(partial(&B, k), 0, xs)
B(k, acc, x) = acc + x * k
```

`partial(&B, k)` returns a function value holding `k`. `fold` calls it with `(acc, x)`, and `B` runs on `(k, acc, x)`.

- A function value made at runtime holds only what it received as inputs, and it reaches the place it is used only by
  being passed along edges. So it has a record wherever it goes, and every cut sees it: nothing it depends on is
  hidden from a cut.
- Each evaluation makes its own function value, and function values never count as the same, so values made from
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

### Evaluations and the trace

- An **evaluation** is one run of an expression on one row of arguments. It holds those arguments and one **record**
  for every node of the expression. A context's **rows** are its evaluations.
- A **record** is what one node did there: its **output**, the **steps** charged at that node, and the evaluations
  made there, which it owns. A call to an expression's definition makes one; a higher-order primitive makes one per
  application of a function it was handed.
- The **trace** is the record of the model's call on each row of `D`, and the budget. Records own evaluations, so the
  trace is a forest under those records, and destroying a record destroys everything made under it.
- Nothing points back up: who owns an evaluation, and every evaluation of an expression, are found by walking down
  from the trace. Evaluations are not deduplicated: two calls with equal arguments are two evaluations.
- Prospective work never touches the trace: what it makes is owned by whoever holds it, and is dropped with it or
  moved into the trace when the work is written. So no row of an unwritten candidate is ever read as real.
- A context has its own row count, unrelated to its caller's: more (an expression run per element by `map` or
  `fold`), fewer, or none.
- The seen inputs of a cut are read evaluation by evaluation: the outputs at its frontier nodes, and, if it contains a
  leaf, the evaluation's arguments; its output is the output at its root there.

### The step budget

Programs that terminate but run too long must be refused, deterministically.

- A **step** is one call of a definition. It is charged inside the callable, so nothing can run uncharged.
- Every trace record has the same **budget**. A counter starts there and drops with every step; at zero the
  evaluation is abandoned by throwing. Each step is also charged to the record whose callable it is: a record holds
  only its own steps, and the steps of the evaluations it owns are theirs.
- A total is counted by walking a record's tree, never stored, so it cannot drift. A trace record's **slack** is the
  budget less its total.
- A partial function returns an optional. The only failures are limits: the budget, and a primitive refusing to build
  a value past its size limit.

### Replacing a cut

Reading, fitting and writing are separate, and only writing changes the model.

- **Reading** a cut gives its region (interior, edges, whether it holds a leaf), its signature, and a row for every
  evaluation of its expression: what the cut saw, what it gave, and the steps its interior took. An evaluation made
  by the cut's interior in another evaluation of the same expression gets no row: the replacement removes it.
- **Fitting** calls the candidate on every row, outside the trace. Each trace record has one counter for all its
  rows: its slack plus the steps the cut frees there, so the candidate may spend what the cut frees and what the
  record has left. A call can run the cut's expression again, through a function it is handed; those evaluations hold
  the cut too, so the candidate is fitted on them as well, their freed steps going back to the same counter. That
  refund comes after the call that made them, so the counter is conservative: it can refuse a candidate that would
  fit, never accept one that does not. One disagreement, or a counter at zero, refuses the candidate and drops
  everything made.
- A trace record's rows are judged together: one may take more than it frees if another frees more than it takes.
- **Writing** evaluates nothing. The cut's nodes become one call node. In every row the interior's records are taken
  out and the record of the candidate's call is put in. Totals are counted, so nothing above needs telling.
- A write that takes records out neither reads nor changes the evaluations made under them: they go with the
  records. Reading a cut and inlining a call both leave them out.

### Branches

Two ways to write if-then-else are both available:

- **Eager**: both arms are evaluated and one result is taken. Both arms have the same rows.
- **Lazy**: the arms are function values, and the condition chooses which one is run. Each arm is its own context.

An arm that is never run has no rows: its seen set is empty.

### Cuts and contexts

- A cut never spans contexts. All of its frontier must be seen simultaneously, in one evaluation.
- A cut lies within one expression. A call is an atom: a cut never descends into the expression it calls.
- A cut may contain a call to an expression's definition. So a whole helper's use can be removed, e.g. a `fold`
  replaced with something else.
- A finer rewrite inside an expression is a cut in that expression's context.
- The arguments of a call stay in the caller's context. To keep them, leave them alone, and rewrite the call whole or
  step inside the callee.

### Evaluation

Running an expression on arguments makes an evaluation and evaluates its root:

1. Evaluate the children (the arguments), recursively, on the C++ stack.
2. A param's record is the evaluation's argument; a reference's is a function value. A call runs its definition's
   callable on the children's outputs, handing it the record being computed and the step counter.
3. Put the record into the evaluation, at this node.

- Only an expression's own callable evaluates it. Everything else, the tracer and higher-order primitives included,
  calls definitions.

## Core and domains

**The core is domain-free.** It owns:

- types and their pool, the equality table, function definitions, nodes and expressions;
- evaluation, the trace it leaves behind, and the step budget;
- cuts: reading their region, signature and rows;
- the rule: fitting a candidate and writing the replacement;
- the laws between contexts: inlining a call, extracting a cut.

It also owns the search: finding cuts (each call's whole subtree, and small cuts with a frontier), the gain of a
candidate (nodes removed, including helpers that become unreachable, less nodes added, including helpers newly
reached), the step finder with its injected strategy (the first gaining step, or the best), the reducer (replace,
then inline, until no step gains), the model solver (each start model the synthesizers propose, traced and reduced)
and the printer. It holds no synthesizer: lookup, constant, projection, bottom-up enumeration with observational
equivalence, the function enumerator and the case laws are the default module's; recursion, memory and loops are
the recursion module's.

Not built yet: extension as a fast path, laws within a context, normal forms, cheap filters, and caching synthesis
across steps.

**A domain supplies:**

- **Primitives**: function definitions, usually typed C++ functions erased to the value signature. Primitives exist
  only for very common concepts (`reverse` on lists); everything else is built from them.
- **Types**, each with its equality. Value equality is only meaningful when values are
  canonical: `2/4` and `1/2` must compare equal, sets need an order. Values that are not finite data need a finite
  observation: an infinite sequence is compared on a prefix. Function values are not canonical and are never compared.
- **Laws** of its primitives, including the definitional ones (unfold a primitive into its definition, fold a
  definition back into the primitive), and normal forms, which make syntactically different but equal terms one term
  so more matches are found.
- **Synthesizers**, registered by the type signature of the cuts they fit (`int → int`, `bool^k → bool`,
  `(list, int) → int`), and **deterministic inverses** for eager decomposition.
- **Cheap filters**: necessary conditions (a modular fingerprint, a degree from finite differences) that reject a
  candidate before evaluation.

Domains may name each other (a list holds integers); the core never names a domain. The map synthesizer derives the
element function's seen inputs and hands them to the element synthesizers it is given.

## Vocabulary

The setting is the one logic synthesis works in (cut-based resynthesis), and its terms carry over:

| Here | Logic synthesis | Meaning |
|---|---|---|
| cut | cut, window | a connected set of nodes, the edges it severs its inputs |
| candidate | — | the function definition offered in a cut's place |
| record | — | what one node did in one evaluation: output, its own steps, evaluations made |
| seen inputs `I_j` | care set | the input tuples that reach the cut |
| `t ≡ j (mod I_j)` | equivalence up to satisfiability don't-cares | agreement on the care set |
| — | observability don't-cares | tuples whose output never reaches the root; not used yet |
| bounded cuts | k-feasible cuts | at most k inputs |

See `docs/open-questions.md` for what is not decided.
