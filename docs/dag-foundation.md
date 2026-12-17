# Shared syntax — plan (for approval; nothing built)

This plan replaces the tree of every function body with a graph in which identical syntax is stored once. It is
built beside the current system: a new branch, a new manifest and runtime, and new infrastructure. Every existing
manifest, runtime, infrastructure type and value object stays as it is. Independent reviews checked this plan;
their correctness findings are folded in.

## 1. The foundation

A **context** is one function body: the model, or one helper. Within a context, nodes are **interned**: two nodes
never have the same content (the same definition and the same children, or the same param index). Building a node
whose content already exists returns the existing node. So a node can be the child of several parents, and of the
same parent more than once, and two outputs of the model can share nodes. Nothing ever has a cycle.

A **usage** of a node is one edge into it: a slot in a parent's children, or a root slot of its context (each output
of the model, and the one root of each helper). Every node keeps the list of its usages. A node with no usages is
freed at once, and each of its children loses one usage, which can free them in turn.

The **size** of a model stays the number of nodes in every context it reaches. Because identical syntax is one node,
a value written once and used in many places is paid once.

The existing value objects already allow this. A body is a map from node IDs to nodes whose children are IDs, so a
child ID can appear under several parents, and an evaluation keeps one record per node ID. The new system reuses
`expression`, `node`, `evaluation`, `record`, `function_definition` and `term` unchanged; what changes is the rule
the new infrastructure keeps (interning) and how it walks. Today's evaluator would evaluate a shared node once per
path and charge it each time, so the new system has its own evaluator (section 6).

## 2. Replacing a cut

A cut is drawn as now: a root is drawn and the cut grows down from it. Because a node can be reached along several
paths, **growth decides once per node, not once per edge**: the first decision about a node (take it in, or make it an
input) holds for every path that reaches it, and the frontier is a set, each node once, in the order a left-to-right
walk from the root first meets it (the order of the cut's inputs and its signature). Then **one usage of the root, or
all of its usages, is chosen** to be replaced. The choice is made before the candidate is written, so it never
includes an edge the candidate itself makes.

Either choice is correct by the one rule as it stands. A node has one column per evaluation of its context, whichever
edge reaches it, so a candidate that gives the root's column on the cut's rows can stand in for the root on any edge
into it.

Writing a replacement:
1. The candidate's syntax is interned into the context, its params standing for the frontier nodes and the context's
   param nodes. Candidate nodes that already exist are reused, including ones that intern to each other; the rest are
   new.
2. Each chosen usage is pointed at the candidate's root.
3. A parent whose children changed has new content, so it is re-interned. If another node already has that content,
   the two are merged: every usage of the parent is pointed at the existing node and the parent is freed. Its own
   parents then have new content too, so this can repeat upwards. It stops because every merge removes a node.
4. Every node left with no usage is freed, downwards.

Records follow the syntax, in every evaluation of the context:
- A new candidate node takes its record from the candidate's fitting, mapped from the candidate's node IDs to the
  context's, as inlining does today. A param node that has to be made again takes its record from the evaluation's
  arguments.
- A reused node keeps its record. It is equal, since the same syntax in the same context gives the same value.
- A parent whose child changed keeps its record, because the one rule says its value did not change. When it merges
  into an existing node, its record is dropped and the existing node's equal record stays.
- A freed node's record is dropped with everything it owns.
- Each row's step total in the trace changes by the steps of the new records minus the steps of the dropped ones.
  It does not change by the fitting's whole call, since reused nodes cost nothing new.

**The cycle rule.** A candidate node can intern onto any existing node, including the cut's root (a candidate that
contains the cut) or a parent of the root. So a candidate is refused if its root is the cut's root, or if any of its
nodes, once interned, is the parent of a chosen usage. With that rule no cycle can arise: a candidate node reaches
only what its children reach, which is other candidate nodes, frontier nodes, param nodes, and the root if the
candidate contains it; none of those reaches anything above the root, so the only way to reach a chosen usage's
parent is for a candidate node to be that parent. A merge target in step 3 has the same children as the parent's new
content, so it does not reach the parent's own parents either.

A helper's root keeps its root-slot usage, so freeing node by node never frees a helper. A helper whose last call is
freed is freed whole, body and stores together.

## 3. Gain and the step budget

Gain is "nodes freed minus nodes added". One **dry run** computes it without writing:
- Added: the candidate's nodes that do not already exist in the context.
- Freed: first the candidate's reuses add usages to existing nodes, then the chosen usages are taken off the root,
  and every node whose usage count reaches zero counts as freed, cascading downwards.
- Helpers are counted as now: a helper whose last call is freed goes with its whole body, and a helper the candidate
  calls for the first time comes with its whole body.

The dry run leaves out the merges of step 3. A merge into an existing node frees the parent in place of anything the
dry run counted, and each merge further up frees one more node, so the real gain is never smaller than the dry run's.
A debug build checks that after every write.

The step budget uses the same dry run, run before fitting. Fitting calls the candidate from scratch, so it charges
the nodes the write will reuse, which the write does not charge again. So when a candidate is fitted, the steps it
may spend on a row are the row's slack, plus the steps that row's freed nodes took, plus the steps that row's reused
nodes already take. Today that is the whole cut interior; with
sharing, an interior node used elsewhere is not freed, so its steps are not refunded. Merges free more steps than
predicted and are not refunded, which errs on the safe side.

## 4. Merging by equal columns

Each context has an **ordered map from a column to the set of its nodes with that column**. A node's key holds its
bits in every evaluation of its context, as a map from each evaluation to that evaluation's column, so an evaluation
can be added to or removed from a key by itself. Keys compare with a comparator that orders evaluations by
`std::less` on their addresses, since the built-in `<` on unrelated pointers is unspecified. An evaluation is owned
through `unique_ptr`, so its address holds while it lives.

The **merge move** draws a node, looks up its column, and picks a partner from the set other than the node itself.
It chooses one usage of the node, or all of them, and points them at the partner. Equal columns in every evaluation
mean the one rule already holds, so the move needs no evaluation. It is skipped for any usage whose parent is the
partner or is reached by the partner, since that would make a cycle; a walk down from the partner finds that out.
Its gain comes from the
same dry run, and it is accepted with the same temperature as a cut replacement.

**Keeping the maps right.**
- A node's column never changes while the node lives, so in the model's context the map changes only when nodes are
  interned or freed.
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

**Inlining** a call node interns the helper's body into the caller, each param standing for the call's argument
node, and points every usage of the call at the result. A param read twice is two edges into one node, so inlining
never refuses except for a primitive. The helper's records move into the caller under the interned IDs; a record for
a node that already existed is dropped as a duplicate.

**Extraction** copies a cut's interior into a new helper and points every usage of the root at one call of it. If an
interior node were also used outside the cut, it would have to stay in the caller with its record while the helper
needs its own, and a call node's evaluations would have to be copied. So **extraction takes only a cut whose
interior is used by nothing outside the cut, leaves aside.** Param nodes and nullary constants are the most shared
nodes of every context, so they are left out of that test: the helper makes its own params and constants anyway.
Extracting and then inlining restores the original, up to node IDs. Inlining a body whose nodes partly exist already
can make a shape that cannot be extracted again; the two are mirror images wherever extraction applies. Stage 3
measures how often extraction is refused. The step budget is checked as today: the call costs one step per row.

**Law matching** works as now, with these changes:
- A pattern variable binds to the frontier node it lands on, and each frontier node is one input, so two variables,
  or two occurrences of one, that land on the same node read the same input. A variable named twice whose occurrences
  land on different nodes matches as today: the second is another input, and the one rule decides whether they agree.
- A node reached by a pattern call on one path and bound to a variable on another would be both inside the cut and
  one of its inputs, so that match is refused.
- A pattern that is a variable alone (a left side `x`, as in `x → and(x, x)`) today reads the whole subtree back as a
  term, which can blow up on a graph. Instead, its cut is the matched node with the node's children as inputs, and the
  rewrite reads `x` as the node's own content over those inputs, which interns back onto the node itself. It is then
  an ordinary cut, under the one rule, the step budget and the cycle rule.

## 6. What changes, and who knows about sharing

**Three parts write, and only they know syntax is shared:**
- **The syntax writer** interns nodes (every node anyone builds goes through it), points usages, re-interns and
  merges changed parents, and frees nodes. It keeps the list of nodes to draw from, the usages, the heat and the
  helpers' caller counts, which today the reach store and its indexers keep with one parent per node.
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
- the model synthesizer, which today reads each kept candidate back as a term and writes the terms as one model; it
  interns each kept body into the one model instead, so output bits share whatever syntax they have in common;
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
after every write that rebuilds every store from scratch and compares: usages, the intern tables, no unreachable node,
no cycle, the column maps, every evaluation's `owners`, and the trace's step totals.

1. Interning, usages, the walker, the syntax writer, the record keeper, the evaluator, the dry run, and cut
   replacement with one usage or all usages. The new manifest's search makes only cut replacements. Run the adder.
2. The column maps and the merge move. Run the adder and the multiplier.
3. Inlining, extraction, laws and the helper moves, so the new search makes every move the current one does.
   Run both again, against the saved results of the current search.

Every stage's runs are checked against the bars of section 7.

My estimate is three weeks, much of it tests.

## 9. The weakest parts, and what holds them

- **Keeping every store in step on every write** (usages, intern tables, column maps, the trace's step totals,
  helper caller counts), above all when a dropped record takes nested helper evaluations with it. Only the syntax
  writer and the record keeper change anything, and the debug check rebuilds everything and compares after every
  write in the tests.
- **Records of interned candidates:** mapping the fitting's records onto context IDs, with reused nodes and remade
  params. Tests cover a candidate that reuses interior nodes, one that reuses nodes outside the cut, and one whose own
  nodes intern to each other.
- **The upward merge cascade.** It is rare, it ends, the dry run leaves it out on the safe side, and a debug check
  confirms the real gain is never smaller than the predicted one.
- **Refunding only freed steps** when fitting. The fitter and the gain use one dry run, so they cannot disagree.
- **Extraction of shared cuts** is ruled out rather than solved, leaves aside. If that blocks helper moves often, it
  needs revisiting.
- **Keys that point at record bits** must be taken out of their map before the record they point at changes or is
  dropped, and put back after. The record keeper does both, in that order, and the debug check compares the maps.
- **Rekeying a helper** reads every node's bits in that helper whenever one of its calls comes or goes. Helpers are
  small, and it is done once per write, but the speed bar has to show it.
- **One usage of a shared parent.** Pointing one usage at a candidate changes that parent for every path through it.
  That is what an edge in a graph means, and the one rule makes it correct, but it is coarser than a tree.

## 10. Predictions

- For the same function, the graph never has more nodes than the tree, so over several seeds the best size is no
  worse than the current search's.
- Start models shrink, because identical subtrees of the BDD's output, and of different output bits, become one node.
- The adder gets much closer to its exact form, which shares every carry.
- On the multiplier, the best keeps falling instead of stalling, and unseen-row accuracy rises above the start
  model's. A 10-minute run will not find the exact multiplier.
- Moves per second fall a little, because of the extra bookkeeping, but stay within the speed bar.
- Held-out accuracy at each row count is at least the current search's, and higher on the adder and multiplier.
