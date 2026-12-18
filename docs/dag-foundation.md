# Shared syntax

This replaces the tree of every function body with a graph in which a node may have several parents. It is built
beside the current system: a new branch, a new manifest and runtime, and new infrastructure. Every existing manifest,
runtime, infrastructure type and value object stays as it is.

**Revised 2026-12-17.** The first version interned every node (equal syntax was always one node), let a write take one
usage of a cut's root, and merged parents upwards when a write made them equal to another node. Its model grew from
its start and its held-out accuracy fell short of the tree's (section 7). This version drops interning, the choice of
one usage and the upward merges: sharing comes only from moves that make it, and a write replaces every usage of what
it replaces.

## 1. The foundation

A **context** is one function body: the model, or one helper. Nodes are **not interned**: two nodes may have the same
content (the same definition and the same children, or the same param index) and stay two nodes. A node becomes the
child of several parents, or of one parent more than once, only by a move that makes it so: a merge of two nodes with
equal columns (section 4), inlining a call whose param is read twice (section 5), or a candidate that reads one of
the cut's inputs twice. Nothing ever has a cycle. A start model is written as one tree per output bit.

A **usage** of a node is one edge into it: a slot in a parent's children, or a root slot of its context (each output
of the model, and the one root of each helper). Every node keeps the set of its usages, its reference count. A node
with no usages is freed at once, and each of its children loses one usage, which can free them in turn.

The **size** of a model stays the number of nodes in every context it reaches, so a node used in many places is paid
once.

The existing value objects already allow this. A body is a map from node IDs to nodes whose children are IDs, so a
child ID can appear under several parents, and an evaluation keeps one record per node ID. An ID names one node for
its whole life and is never reused: a write makes new nodes with new IDs and points the old root's parents at them,
which costs one step per parent, less than the records every write rewrites in each row.

## 2. Replacing a cut

A cut is drawn as now: a root is drawn and the cut grows down from it. Because a node can be reached along several
paths, **growth decides once per node, not once per edge**: the first decision about a node (take it in, or make it an
input) holds for every path that reaches it, and the frontier is a set, each node once, in the order a left-to-right
walk from the root first meets it (the order of the cut's inputs and its signature). Any node may root a cut, and any
node below it may be inside it, whoever else uses it.

**Every usage of the cut's root is replaced.** The root has one column per evaluation of its context, whichever edge
reaches it, so a candidate that gives that column on the cut's rows stands in for it on every edge. The cut's
**interior** (its nodes other than the root) loses only the usages that come from inside the cut: a node of the
interior that a parent outside the cut still uses stays, with its record, and only what is left with no usage goes.

Writing a replacement:
1. The candidate's body is written into the context as new nodes. Each param of the candidate standing for one of
   the cut's edges is that edge's node. Each param standing for an argument of the context is the first param node of
   the interior with that index, if the cut has one, and a new param node otherwise. A body node read twice is one
   node with two usages.
2. Every usage of the cut's root is pointed at the candidate's root.
3. Every node left with no usage is freed, downwards.

A candidate whose root is the cut's root itself (a param node, cut alone, projected onto itself) would change nothing
and is refused.

Records follow the syntax, in every evaluation of the context:
- A new candidate node takes its record from the candidate's fitting, mapped from the candidate's node IDs to the
  context's. A new param node takes its record from the evaluation's arguments.
- A parent whose child changed keeps its record, because the one rule says its value did not change.
- A freed node's record is dropped with everything it owns.
- Each row's step total in the trace changes by the steps of the new records minus the steps of the dropped ones.

A helper's root keeps its root-slot usage, so freeing node by node never frees a helper. A helper whose last call is
freed is freed whole, body and stores together.

## 3. Gain and the step budget

Gain is exact: the nodes that actually die, less the nodes the candidate adds. One **dry run** computes it without
writing, and the write then does what it planned:
- Added: every node of the candidate's body, except params that stand for existing nodes (edges, or param nodes of
  the interior).
- Freed: first the new nodes' edges into existing nodes add usages, and the root's usages move from the cut's root
  to the candidate's; then every node whose usage count reaches zero counts as freed, cascading downwards.
- Helpers are counted as now: a helper whose last call is freed goes with its whole body, and a helper the candidate
  calls for the first time comes with its whole body.

The integration tests check that the gain the dry run plans is exactly the change in size after the write.

The step budget uses the same dry run, run before fitting: the steps a candidate may spend on a row are the row's
slack plus the steps that row's freed nodes took. An interior node used outside the cut is not freed, so its steps
are not refunded.

## 4. Merging by equal columns

Each context has an **ordered map from a column to the set of its nodes with that column**. A node's key holds its
bits in every evaluation of its context, as a map from each evaluation to that evaluation's column, so an evaluation
can be added to or removed from a key by itself. Keys compare with a comparator that orders evaluations by
`std::less` on their addresses, since the built-in `<` on unrelated pointers is unspecified. An evaluation is owned
through `unique_ptr`, so its address holds while it lives.

The **merge move** draws a node, looks up its column, and picks a partner from the set other than the node itself.
It points every usage of the node at the partner. Equal columns in every evaluation mean the one rule already holds,
so the move needs no evaluation. It leaves out any usage whose parent is the partner or is reached by the partner,
since that would make a cycle; a walk down from the partner finds that out. Its gain comes from the same dry run, and
it is accepted with the same temperature as a cut replacement.

**Keeping the maps right.**
- A node's column never changes while the node lives, so in the model's context the map changes only when nodes are
  written or freed.
- A helper's evaluations come and go as its calls do: argument unwinding, a freed or merged call node, inlining,
  extraction, and new candidates that call it. Whenever an evaluation of a helper is added, removed or moved, the
  helper's map is updated **node by node**, not key by key: two nodes that agree on the evaluations so far can differ
  on a new one, and removing one can make two nodes agree, so a set can split or two sets can join. Before the records
  change, each node of the helper is taken out of the set under its current key (read from its records), and a key
  whose set empties is removed; after, each node is put into the set under its new key. So every set always holds
  nodes whose columns are equal in every evaluation, which the merge move relies on.
- Records are added, dropped and moved only through the record keeper, which walks every evaluation a record owns,
  all the way down, updates each one's helper map, and keeps each evaluation's `owners` (the nodes whose records own
  evaluations, which the evaluation finder walks) under the context's node IDs. Nothing else touches records.

## 5. Laws between contexts

**Inlining** a call node writes the helper's body into the caller as new nodes, each param standing for the call's
argument node, and points every usage of the call at the result. A param read twice is two edges into one node, so
inlining never refuses except for a primitive. The helper's records move into the caller under the new IDs.

**Extraction** copies a cut's interior into a new helper and points every usage of the root at one call of it. If an
interior node were also used outside the cut, it would have to stay in the caller with its record while the helper
needs its own, and a call node's evaluations would have to be copied. So **extraction takes only a cut whose
interior is used by nothing outside the cut, leaves aside.** Param nodes and nullary constants are the most shared
nodes of every context, so they are left out of that test: the helper makes its own params and constants anyway, and
the call reads the interior's param nodes as the replacement does. Extracting and then inlining restores the
original, up to node IDs. Stage 3
measures how often extraction is refused. The step budget is checked as today: the call costs one step per row.

**Law matching** works as now, with these changes:
- A pattern variable binds to the frontier node it lands on, and each frontier node is one input, so two variables,
  or two occurrences of one, that land on the same node read the same input. A variable named twice whose occurrences
  land on different nodes matches as today: the second is another input, and the one rule decides whether they agree.
- A node reached by a pattern call on one path and bound to a variable on another would be both inside the cut and
  one of its inputs, so that match is refused.
- A pattern that is a variable alone (a left side `x`, as in `x → and(x, x)`) today reads the whole subtree back as a
  term, which can blow up on a graph. Instead, its cut is the matched node with the node's children as inputs, and the
  rewrite reads `x` as the node's own content over those inputs, written as a new node in its place. It is then an
  ordinary cut, under the one rule and the step budget.

## 6. What changes, and who knows about sharing

**Three parts write, and only they know syntax is shared:**
- **The syntax writer** writes nodes (every node anyone builds goes through it), points usages and frees nodes. It
  keeps the list of nodes to draw from, the usages, the heat and the helpers' caller counts, which today the reach
  store and its indexers keep with one parent per node.
- **The record keeper** adds, drops and moves records, keeps each row's step totals in the trace, and keeps every
  context's column map.
- **The dry run** of section 3.

**Everything else reads,** and anything that needs a node's descendants asks **one walker**, which keeps a visited
set, so a walk costs distinct nodes and the walker is the only reader that knows the syntax is a graph.

**New versions are needed of every part that builds syntax or assumes one parent:**
- the term writer (start models and synthesized helpers), the cut copier and the wired call maker, which build syntax
  and so go through the syntax writer;
- the reach store and the node indexers, replaced by the syntax writer's stores;
- the region finder and the random cut maker (per-node decisions, frontier sets, a root weighted by the capped number
  of distinct nodes below it);
- the gain finder (the dry run), the row reader and candidate fitter (freed steps only), the syntax and record
  replacers, the cut replacer;
- the call inliner, syntax inliner and record inliner; the cut extractor, syntax extractor and record extractor;
- the law matcher (section 5);
- the partner finder, whose test for two cuts overlapping compares their interiors and would reject most pairs once
  leaves are shared, so it compares interiors leaves aside. A kept cut can also go stale in a new way, its root keeping
  its ID while its children change, so before using one it finds the cut's region again and drops it unless the root
  is still in the model and every frontier node is still below the root;
- the helper creator and helper reuser, which today take a cut's interior size as what a write saves, and use the
  dry run instead;
- the neighbourhood warmer, which warms up through every usage;
- the tracing evaluator, which returns a node's record if the node was already evaluated, and the column fitter path
  it serves;
- the model printer, which prints each node used more than once on its own line, by name.

The size counter, synthesizers, candidate collector, transposers, step charger and counter, annealing, random
source and stores without syntax are reused as they are. The term reader is used only on a candidate's own body,
which is a small tree, so it is reused too.

## 7. Requirements: efficiency and generalization

The new search must not cost much speed, and above all must not cost generalization. Each stage is held to these
bars, measured native against the current search on the same problems, seeds, training rows and run length, with
2,000 held-out rows:
- **Generalization:** held-out bit accuracy and whole-row accuracy are no lower than the current search's, judged by a
  significance test over the held-out rows, at 3,000, 6,000 and 12,000 training rows. This bar is the hardest one: a
  stage that misses it does not go on until the cause is found and fixed.
- **Speed:** moves per second are at least 85% of the current search's.
- **Memory:** peak memory is at most 1.5 times the current search's.

Sharing can lower generalization in one way to watch for: it makes a memorizing model cheaper too, since equal
subtables become one node. The truth gains far more (the multiplier tree is about 59 K nodes, its circuit a few
hundred), so smaller should still mean truer, but the held-out bar is what decides it.

To keep the cost down from the start:
- A column-map key points at the bits in the node's records instead of copying them, so the maps add little memory.
- The debug check that rebuilds every store runs only in debug builds, never in a benchmark.
- The walker's visited set is reused between walks, cleared rather than rebuilt.
- Rekeying a helper is done once per write, after all of that write's record changes, not once per changed
  evaluation.

### Measured after stages 2 and 3 (2026-12-17)

The 8-bit adder (16 inputs), 3,000, 6,000 and 12,000 training rows and 2,000 held-out rows drawn apart by the seed,
five minutes per run, four runs at a time, `solvers/richter/test/benchmark/richter_dag_comparison.cpp`. Both searches
start from the same model with the same held-out accuracy.
- **Memory: met.** At first peak memory was 2.4 to 8.6 times the tree's. The peaks came from synthesis and helper
  reuse on cuts inside a helper: such a cut sees every row of every call (200 calls of 12,000 rows), and all of them
  were made examples before the repeats were dropped. `cut_row_deduplicator` drops them as they are read, giving the
  same examples in the same order, so the search makes the same moves; peak memory is now 0.6 to 1.36 times the
  tree's.
- **Speed: met in total.** Over all runs of one row count, moves per second are 1.5 to 2.75 times the tree's. One run
  of either search may be several times slower than another: nearly all of a move is the boolean synthesizers
  (enumeration about 60%, the BDD about 35%), shared by both, and their cost grows with the distinct rows a cut sees.
- **Generalization: not met.** Over ten seeds the held-out whole-row accuracy is about half a point lower than the
  tree's at 3,000 and 12,000 rows (paired test over the held-out rows, p < 0.05), though the search makes several times
  more moves. The model also grows from its start (about 1,250 nodes to 1,600) where the tree's shrinks by about 30%:
  sharing makes a memorizing model cheaper, as feared above. What was tried, as settings only:
  - Taking every usage on every rewrite (`all_usages_permille` 1000 for 500): no better over ten seeds.
  - No merges: far worse (3,000 rows, 342 rows only the tree got right against 85).
  - Temperature 1.0 for 2.0: the model shrinks (about 1,100 nodes) and 3,000 rows match the tree (p = 0.88), but
    12,000 rows are still lower (p < 0.001).

## 8. Order of work

Each stage ends with every test passing, every integration test ending with `expect_trace_is_fresh`, and a debug check
after every write that rebuilds every store from scratch and compares: usages, no unreachable node, no cycle, the
column maps, every evaluation's `owners`, and the trace's step totals.

1. Interning, usages, the walker, the syntax writer, the record keeper, the evaluator, the dry run, and cut
   replacement with one usage or all usages. The new manifest's search makes only cut replacements. Run the adder.
2. The column maps and the merge move. Run the adder and the multiplier.
3. Inlining, extraction, laws and the helper moves, so the new search makes every move the current one does.
   Run both again, against the saved results of the current search.
4. The revision (2026-12-17): no interning, every usage of a cut's root replaced, no upward merges. Run the adder
   again against the tree.

Every stage's runs are checked against the bars of section 7.

My estimate is three weeks, much of it tests.

## 9. The weakest parts, and what holds them

- **Keeping every store in step on every write** (usages, column maps, the trace's step totals, helper caller
  counts), above all when a dropped record takes nested helper evaluations with it. Only the syntax writer and the
  record keeper change anything, and the tests rebuild every store and compare after every write.
- **Records of written candidates:** mapping the fitting's records onto context IDs, with shared edges, shared param
  nodes and new params. Tests cover each.
- **Refunding only freed steps** when fitting. The fitter and the gain use one dry run, so they cannot disagree.
- **Extraction of shared cuts** is ruled out rather than solved, leaves aside. If that blocks helper moves often, it
  needs revisiting.
- **Keys that point at record bits** must be taken out of their map before the record they point at changes or is
  dropped, and put back after. The record keeper does both, in that order, and the tests compare the maps.
- **Rekeying a helper** reads every node's bits in that helper whenever one of its calls comes or goes. Helpers are
  small, and it is done once per write, but the speed bar has to show it.
- **Every usage of a shared root.** A write changes the root for every path through it. That is what an edge in a
  graph means, and the one rule makes it correct; a node of the cut that others use is kept, so nothing outside the
  cut loses syntax it reads.

## 10. Predictions

- Start models are the tree's, so both searches start equal; sharing appears only where a move finds it.
- With no interning a memorizing model is no cheaper than in the tree, so the model should shrink from its start as
  the tree's does, and held-out accuracy should be at least the tree's.
- Moves per second stay within the speed bar.
