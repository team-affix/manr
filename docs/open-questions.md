# Open questions

What `docs/semantics-based-reduction.md` does not yet decide.

## Working list

What is being designed now, in the order it came up.

- **Argument unwinding.** Erasing a position's record frees every invocation made beneath it (RAII through owned
  subcalls), and each deregisters from its registry. Built for subcalls; to be carried over to the record below.
- **Uniform callables.** Every definition is a name, a signature and a callable; a body's callable runs the evaluator
  on its context. The evaluator never branches on kind and never calls itself directly. A store maps a body's
  definition to its context ID, for syntax work (inlining, size); the evaluator is never injected with it.
- **Current point and call sites.** The evaluator publicly stores where it is (invocation, position, remaining steps),
  saved and restored by a guard in `evaluate`, so a primitive calling back into `evaluate` attaches its invocation in
  the right place. Each invocation keeps its call site (parent invocation, position) and its data row's root.
- **Position records.** An invocation maps each node to one record: output, `evaluation_steps`, subcalls (a list,
  often empty).
- **Budgeted evaluation.** A step is one node evaluated. Every data row has the same budget. The counter decrements on
  entry and throws at zero; a node's `evaluation_steps` is the counter at entry minus at exit. A candidate's counter is
  its data row's slack (budget minus the root's steps) plus the cut's spend there, shared by the cut rows of that row.
  The checker catches and rejects. Accepting splices each cut row (erase the cut's records, write the candidate's,
  import its subcalls, set call sites) and adds `new − old` above the cut and up the call sites.
- **Node IDs.** Each node in a body gets its own ID, numbered within its context, replacing derived positions, so a
  replacement does not re-key the frontier subtrees. Nodes know their parents.
- **Shared nodes.** A node with two parents is evaluated once. Cutting one of its uses alone must split it, without
  copying eagerly; how is open. The walk above a cut must visit each ancestor once.
- **Definition order and cleanup.** A body may only call definitions older than itself, so no recursion and the call
  graph is acyclic; definitions are reference counted and a body's syntax and context go when its count reaches zero.
  Primitives are held by their module, so theirs never does.
- **Types.** Interned; function types keep references typed by what they name (done in the design doc, not in code).

## Representation

- **Removing abandoned bodies.** A body no call or reference reaches any more must go. Reference counting was
  proposed; it is not decided.
- **Recursion.** Whether a body may call itself.

## Tracing

- **Re-evaluating after a replacement.** Only the replaced syntax is evaluated again, on the invocations of its
  context; the rest of the tree is unchanged. The subtrees under the frontier that the replacement keeps move to new
  positions, and their outputs and subcalls must move with them.
- **Cost of tracing.** Seen inputs at every position, including inside every body, after every replacement. Only the
  replaced interior needs tracing again, but the data structure for an incremental trace is not designed.

## Cuts

- **Which cuts to try.** All bounded cuts is too many. Candidate priors: cuts whose seen inputs collapse far below
  their size suggests, cuts that recur across the tree, cuts reached by few tuples. This is likely where detectors
  earn their keep.
- **Bounds.** The cut width (number of inputs) and fragment size, as limit parameters.
- **Finding the wiring** when the replacement is another cut of the same expression: permutations and subsets of the
  input edges, matched by type.
- **Indexing.** Extension is transitive and can be indexed over positions. The general rule is not, so each
  replacement is checked directly. Which index serves both?

## Moving between contexts

- **Laws that move computation between contexts**: inlining a body, floating a `let`, map fusion. Do they live in
  the core or in a module off the core?

## Search

- **Strategy.** Best-first, MCTS, or something new built around cuts. The old searches were removed with the old
  rules.
- **Shrinking only, or not.** A replacement that grows the expression (writing a hard shape as a combinator over a
  lookup table of its step, then fitting the step later) is sound but not shrinking. Do we allow it, or require
  detectors to be eager and emit finished terms?

## Freedom beyond seen inputs

- **Observability don't-cares.** Tuples a cut does see, but whose output never reaches the root (multiplied by 0, in
  a branch not taken). Using them gives more freedom, but changes values downstream, so other cuts' seen inputs go
  stale. Not used yet.

## Domains

- **How a domain is packaged**, and whether domains stay in this repository (yes, while the core changes).
- **The regression gate.** The old benchmarks were removed with the old system. A new corpus and gate come back with
  the first domain.
