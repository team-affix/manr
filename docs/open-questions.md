# Open questions

What `docs/semantics-based-reduction.md` does not yet decide.

## Representation

- **Search states.** There is one live state, changed in place. Whether a search copies it, undoes writes, or
  replays them is not decided.
- **Sharing within an expression.** An expression is a tree, so a subterm used twice is evaluated twice. A `let` is a
  call to a helper; whether anything cheaper is wanted is open.
- **Recursion.** No expression reaches itself in syntax. Repetition comes from primitives (`fold`, a `while`). Whether
  syntax ever needs recursion is open.

## Tracing

- **Stale reads.** A cut trace and a prepared replacement are stale once anything is written, and hold addresses
  of evaluations a write may destroy. Nothing detects a stale one; how the search holds them decides whether a
  stamp is needed.
- **The conservative counter.** When a candidate runs the cut's expression again, the steps that inner cut frees are
  credited only after the call that made it, so a candidate that fits only with that refund is refused.
- **Memory.** One record per node per evaluation, and values are copied into each. Fine for small data; to be
  measured with the first domain.
- **Walking up the calls.** Finding a row's data row, and telling everything above a row about new steps, walks the
  call sites: linear in call depth, once per row.
- **Deduplicating evaluations.** Two calls with equal arguments are two evaluations. Sharing them would save work in
  small domains and needs the types' hashes.
- **Calls pile up.** A replacement leaves a call to the candidate; only inlining removes it, and a call whose callee
  reads a computed argument twice cannot be inlined. The search must inline, and may need a `let`.

## Cuts

- **Which cuts to try.** All bounded cuts is too many. Candidate priors: cuts whose seen inputs collapse far below
  their size suggests, cuts that recur across the tree, cuts reached by few tuples. This is likely where detectors
  earn their keep.
- **Bounds.** The cut width (number of inputs) and fragment size, as limit parameters.
- **Finding the wiring** when the replacement is another cut of the same expression: permutations and subsets of the
  input edges, matched by type.
- **Extension.** Not built: every replacement is checked by calling the candidate.
- **Indexing.** Extension is transitive and can be indexed over cuts. The general rule is not, so each
  replacement is checked directly. Which index serves both?

## Moving between contexts

- **More laws.** Inlining a call and extracting a cut are in the core. Floating a `let` and fusing two `map`s are
  not built.
- **Extraction and the budget.** Extracting a cut costs each row one step, so a row with no slack refuses it.
  Whether sharing should be free is open.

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
