# Open questions

What `docs/semantics-based-reduction.md` does not yet decide.

## Representation

- **The start state.** Is the data a lookup-table primitive inside the model (`table(case(in, out), ...)`), or is
  the model only the formula, with `D` held beside it as the model's seen inputs? The second keeps the model free of
  data; the first makes the start state an ordinary model the rule can shrink.
- **Removing abandoned bodies.** A body no call or reference reaches any more must go. Reference counting was
  proposed; it is not decided.
- **Recursion.** Whether a body may call itself, and how rows stay aligned when an activation of a context starts
  before another of the same context has finished.
- **Polymorphic primitives.** A column's type comes from its producer's signature, which works while every
  signature is monomorphic. `if`, `apply`, `fold` and `partial` are naturally polymorphic. Either a module makes one
  definition per type it needs (`if` over integers, `if` over lists), or a call node carries its instantiated type.
- **Multi-output cuts.** In a tree a connected fragment has one output. With shared subterms (a DAG) a fragment can
  have several. Are those cuts, or only single-output ones?

## Tracing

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
