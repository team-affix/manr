# Aki handoff

Branch `feature/branching-search`. Aki = Monte Carlo tree search (single-player UCT, mixmax) over MANR moves.

## User's directives

- Every random draw in a move is a tree-search choice. Rollouts draw by odds; the tree learns.
- Offer only valid options. Validity depends on the choice.
- Moves stay microscopic: no eager enumeration (no best-of-N cuts, no wire-set search). The search does that work.
- Target: a move in 10 ms or less.
- Episode depth grows at a fixed interval of 100 to 1,000 episodes, never every episode. 10,000 moves is a fine start.
- The goal is generalization; node count is only the means. A couple of nodes off the optimum doesn't matter.
- Max-value backtracking ("camping", dbUCT) is deferred.
- Follow CLAUDE.md and `.claude/rules` strictly: one capability per injected template parameter.

## What aki does now

- **Place:** a move chooses a node, weighted by heat × min(16, nodes below it).
- **Kind:** then a kind of move valid there: a law that never grows the model, a law that may (or inlining the helper the place calls), a merge, reusing a helper, creating one, or cut replacement.
- **Cut replacement:** the cut grows from the place by choices. Wires are built one choice at a time (`choosing_wire_proposer`), then a candidate or keeping the cut.
- **Replay:** node IDs restart at each episode, so the same choices give the same model. A test checks this.
- **Widening:** opens options heaviest odds first.

## Results

Remeasured on one seed (1) each, 1,000 random training rows, temperature 0.25, benchmark built with `-O3 -mpopcnt`
(the 6-bit run without `-mpopcnt`). Oldham's numbers were not remeasured.

- **6-bit add** (3,096 held out, 1,230-node start, episodes of 10,000 moves): 29 nodes and every held-out row right
  within the first minute, found in the second episode.
- **10-bit add** (3,000 held out, 3,850-node start, episodes of 50,000 moves): every held-out row right by minute 3
  (92 nodes, move 24,255, first episode); 70 nodes at the end of the first episode, 63 at the end of the second
  (move 99,657, minute 9), nothing smaller in the next 7 minutes. The 63 is a ripple carry of `maj` with bits 3 to 5
  still tangled, and no helper; a hand-written one is about 50.
- **The tree search has not been tested by either**: both were found within two episodes, each a long walk from the
  start model, before the tree holds any statistics. Short episodes that grow were not tried.

## Open problems

1. **10-bit add moves:** about 30 ms each at the start without `-mpopcnt`, 15 ms with it (first 600 moves), and
   about 5 ms averaged over a run as the model shrinks. Sampled stacks put about 90% of the time under
   `choosing_wire_proposer`, mostly `informative_wire_weigher::weigh_wires`, which re-weighs every candidate wire at
   every building step. The makefile does not pass `-mpopcnt`: `make build/benchmark RELEASE_CXXFLAGS="-O3 -mpopcnt"`.
2. **Rule violations: fixed**, except one left on purpose:
   - `id_maker` is the doer of `make_id` over `id_store`, which keeps the next ID.
   - `rank_spreader` spreads the ranks for `cut_indexer` and `wiring_drawer`.
   - `evaluation_picker` picks the evaluations for `dag_merge_perturber`, `dag_model_indexer` and `placed_move_lister`.
   - `placed_model_perturber` is split: `placed_move_lister`, `placed_kind_chooser`, `placed_move_maker`.
   - `helper_call_finder` finds a helper call for `placed_move_lister` and `model_restorer`. About ten older types
     (`node_unindexer`, `gain_finder`, `dag_call_indexer`, ...) still make the same check inline.
3. **Composition smell: fixed.** Aki's manifest owns the shared-syntax manifest (`dag_`) and its own few extras
   (`maj`, `xor3`, `mux`, the wire pieces); its settings are the shared-syntax ones, the wire temperature, the tree
   search's and the episode depth. No Oldham, Mallet, Kanamori or Gutenberg inside.
4. **Benchmark reporting: fixed.** Aki searches a move at a time (`episode_runner::run_moves`), so a snapshot
   lands every minute, in the middle of an episode if need be. An iteration is a move.

## Running it

```
MANR_SOLVER=aki MANR_PROBLEM=add MANR_WIDTH=6 MANR_ROWS=1000 MANR_HELD=3096 MANR_SEED=1 MANR_SECONDS=600 \
MANR_TEMPERATURE=0.25 MANR_MOVE_INCREMENT=10000 MANR_EPISODES_PER_INCREMENT=1000 \
./build/benchmark --gtest_filter='*SearchesTheAdderOnce'
```

`make build/benchmark` builds it. Oldham: `MANR_SOLVER=oldham MANR_MAX_WIRE_SET_TRIES=200 MANR_DELIBERATE_CUTS=4`.
