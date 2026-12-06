# Core implementation plan

Working plan for branch `feature/richter-core`. It covers the domain-free core without the search: representation,
evaluation and tracing, the budget, reading a cut, preparing and writing a replacement, and the two laws that move
syntax between bodies. This file is deleted when the work is done; the design doc is rewritten to match in the last
phase.

Out of scope, because their shape is not decided: the search, enumerating cuts, the enumerator, synthesizers (the
lookup synthesizer included), the printer, the size measure, manifests and runtimes.

## The design in one paragraph

A **body** is the syntax of one function: a tree of nodes keyed by globally unique node IDs. A **definition** is a
name, a signature and a callable; a body's callable runs the evaluator on its body. The only way anything is ever
evaluated is by invoking a body on arguments, which returns an **invocation**: one **record** per node (output, steps,
the invocations made there). A **candidate** is a function definition. Preparing a replacement is read-only on the
model: the candidate is invoked on each row of the cut into the scratch registry, under a step counter. Writing a
replacement swaps the cut's interior for one call to the candidate; the candidate's invocations are already in their
final shape. Inlining and extracting are mirror laws that move nodes and records with no evaluation.

## Decisions taken while planning

- **A body is identified by its `body` object** (held by `std::shared_ptr`). `context_id` goes. The registry is keyed
  by `const body*`; an invocation holds a `std::shared_ptr<const body>`, so a body outlives its rows by construction.
- **`function_pool` is an index of live body definitions**: definition → body. The maker inserts, the definition's
  deleter erases. A candidate is in it from birth; "the model" is what the model's definition reaches, not the pool.
  The evaluator is never injected with the pool.
- **A reference is a node kind**, not a nullary definition: `node::reference {definition}` evaluates to a function
  value, costs no step. Mentions are then visible in syntax, which the cycle search and lifetimes need.
- **No ranks.** A cycle can only be made by a candidate that mentions an existing body, and the test only matters when
  a replacement is prepared, so it is a search from the candidate's body for the cut's body (`mention_finder`).
- **Each data row stores its slack** (budget minus steps spent), not its steps. Only `model_tracer` knows the budget.
- **No wiring object.** A candidate takes the cut's inputs positionally: the edges left to right, then, if the cut
  holds a leaf, every argument of the body. Unread inputs are removed by inlining.
- **Types**: `type` becomes the interned type (a base `std::type_index` or a `function_signature`); the descriptor is
  renamed `type_descriptor`.
- **Naming**: no `check_` verbs (rule). Prospective work is `try_trace` / `try_prepare`; writing is `replace_cut`.

## Invariants (each gets a test, and a debug assert where cheap)

1. Every node of a live body has exactly one parent link, and `parent` agrees with the parent's `children`.
2. Every invocation of a body has one record per node of that body, no more.
3. `record.steps` = steps charged while that node's callable ran (its own call, calls it applied, invocations it
   owns). Param and reference records have 0.
4. A data row's slack = budget − sum of `steps` over its root invocation's records.
5. `invocation.site` names the record that owns it; a root has a null caller. It never changes after creation,
   except when inline or extract move the owning record.
6. The main registry holds exactly the invocations reachable from the data rows; the scratch registry is empty
   between operations.
7. `function_pool` has an entry for exactly the live body definitions.
8. No body reaches itself through calls and references.

## Value objects (`core/hpp/value_objects/`)

| Type | Fields |
|---|---|
| `type` | `std::variant<std::type_index, function_signature> content` (interned; compared by pointer once interned) |
| `type_descriptor` | `equals`, `hash` (was `type`) |
| `function_signature` | `std::vector<const type*> parameter_types; const type* return_type` |
| `node_id` | `using node_id = size_t` |
| `call_site` | `invocation* caller; node_id node` |
| `function_definition` | `name; signature; callable`, with `callable = std::function<std::any(const call_site&, size_t& remaining_steps, const std::any* arguments)>` |
| `function_value` | `std::shared_ptr<const function_definition> definition; std::vector<std::any> captured` |
| `node` | `content = variant<param{index}, call{shared_ptr<const function_definition>, vector<node_id> children}, reference{shared_ptr<const function_definition>}>; std::optional<node_id> parent` |
| `body` | `node_id root; std::unordered_map<node_id, node> nodes` |
| `record` | `std::any output; size_t steps; std::vector<std::unique_ptr<invocation, invocation_releaser>> subcalls` |
| `invocation` | `std::shared_ptr<const body> callee; std::vector<std::any> arguments; call_site site; std::unordered_map<node_id, record> records` |
| `evaluation_failure` | `reason` (nested enum: `step_budget_exhausted`, `size_limit_exceeded`); thrown by value |
| `example` | `std::vector<std::any> inputs; std::any output` (the seam; `D` is a vector of these) |
| `traced_call` | what `example_tracer` is asked to run: `inputs; expected; call_site site; size_t* remaining_steps` |
| `cut` | `const function_definition* body; node_id root; std::vector<node_id> frontier` |
| `cut_region` | `std::vector<node_id> interior; std::vector<node_id> edges; bool reads_arguments` (replaces `cut_inputs`) |
| `cut_row` | `invocation* row; example seen; size_t freed_steps; const invocation* data_row` |
| `cut_replacement` | prepared, move-only: `cut; region; candidate; node_id call_node; rows {invocation* row; unique_ptr made; size_t freed_steps; size_t spent_steps}` |

## Infrastructure (`core/hpp/infrastructure/`)

Passive stores:

| Store | Functions |
|---|---|
| `type_pool` | `intern(type)` (with `type_hasher`, a functor) |
| `type_table` | `insert(std::type_index, type_descriptor)`, `get` |
| `function_pool` | `insert(const function_definition*, std::shared_ptr<body>)`, `get(const function_definition*)` (null for a primitive), `erase` |
| `invocation_registry` | `make_invocation(callee, site, arguments)`, `get_body_invocations(const body*)` (a vector, creation order with swap-remove; index kept in a private map), `import_invocation`, `erase_invocation` |
| `data_row_store` | `insert_data_row(root, slack)`, `get_slack(root)`, `set_slack(root, slack)`, `get_data_rows()` |

Deleters (functors): `invocation_releaser` (registry), `function_definition_releaser` (pool).

Active infra, one verb each:

| Doer | Verb | Collaborators (capabilities) |
|---|---|---|
| `node_id_maker` | `make_node_id()` | — |
| `charged_callable` (functor) | `operator()`: charge one step or throw, then run the wrapped callable | — |
| `primitive_definition_maker` | `make_primitive_definition(name, signature, callable)` wraps in `charged_callable` | — |
| `tracing_evaluator` | `evaluate(callee, site, arguments, remaining_steps)` → owned invocation | `IMakeInvocation` |
| `body_callable` (functor) | `operator()`: evaluate the body, attach the invocation at the call site, return the root output | `IEvaluate` |
| `body_definition_maker` | `make_body_definition(name, signature, body)` (charged `body_callable`, pool insert, releaser) | `IEvaluate`, `IInsertBody` |
| `function_value_applier` | `apply_function_value(value, site, remaining_steps, arguments)` (captured first) | — |
| `example_tracer` | `try_trace(definition, calls)` → invocations and steps, or nothing on a mismatch or failure | `IEvaluate`, `IGetBody`, `IGetTypeDescriptor` |
| `model_tracer` | `try_trace_model(definition, examples, step_budget = k_core_default_step_budget)` | `ITryTrace`, `IImportInvocation`, `IInsertDataRow` |
| `cut_region_finder` | `find_region(cut)` | `IGetBody` |
| `cut_signature_finder` | `find_signature(cut, region)` | `IGetBody`, `IInternType`? (only if a type must be built) |
| `cut_row_reader` | `read_rows(cut, region, invocations)` skips rows about to die, finds each data row | `IGetBody` |
| `mention_finder` | `find_mentioner(from, target)` | `IGetBody` |
| `replacement_preparer` | `try_prepare(cut, candidate)` → `std::optional<cut_replacement>` | `IFindRegion`, `IReadRows`, `IGetBodyInvocations0` (main), `IGetBodyInvocations1` (scratch), `IGetSlack`, `IMakeNodeId`, `ITryTrace`, `IFindMentioner`, `IGetBody` |
| `step_propagator` | `propagate_steps(from, difference)` up the call sites to the data row's slack | `IGetSlack`, `ISetSlack` |
| `cut_syntax_replacer` | `replace_syntax(cut, region, candidate, call_node)` → the new param node IDs | `IGetBody`, `IMakeNodeId` |
| `cut_record_replacer` | `replace_records(row, region, call_node, param_nodes, made, spent_steps)` → the records taken out | — |
| `cut_replacer` | `replace_cut(replacement)` | `IReplaceSyntax`, `IReplaceRecords`, `IImportInvocation`, `IPropagateSteps` |
| `call_inliner` | `inline_call(body, call_node)` | `IGetBody`, `IGetBodyInvocations`, `IPropagateSteps` |
| `cut_extractor` | `extract_cut(cut, name)` → the helper's definition | `IFindRegion`, `IFindSignature`, `IMakeBodyDefinition`, `IMakeInvocation`, `IMakeNodeId`, `IGetBodyInvocations`, `IGetSlack`, `IPropagateSteps` |

Dependency order has no cycle between types: the evaluator knows only `IMakeInvocation`; a body's callable reaches the
evaluator, and the evaluator reaches callables only through `std::function`.

## How the pieces work

**Evaluating.** `evaluate` makes an invocation (scratch registry) and evaluates the body's root node recursively. For
a call: evaluate the children; create the record; note `remaining_steps`; run `definition->callable(call_site{made,
node}, remaining_steps, values)`; `record.steps` is the drop in `remaining_steps`; store the output. A param reads an
argument; a reference makes a `function_value`. `charged_callable` charges every call of every definition. A body's
callable pushes the invocation it made into `site.caller->records.at(site.node).subcalls`.

**Tracing the model.** `model_tracer` runs the model on each example with a fresh budget and a null call site, through
`example_tracer`. If every output matches, it imports each root into the main registry and inserts the data row with
its slack. Nothing is written otherwise.

**Preparing a replacement** (read-only on the model):

1. A candidate whose return type is a function type is refused. A candidate whose body reaches the cut's body is
   refused (`mention_finder`).
2. `find_region`; `read_rows` over the main registry's invocations of the cut's body. A row is skipped when a call
   site on its chain to the root is a node of the cut's interior: it will not exist afterwards. Each row's
   `freed_steps` is the sum of `steps` over the interior's records.
3. One counter per data row: its slack plus the `freed_steps` of its rows.
4. Reserve the call node's ID. For each row, a `traced_call` with site `(row, call_node)` and that data row's
   counter. `try_trace` runs them all.
5. Read the scratch registry's invocations of the cut's body that appeared; for those not about to die, credit their
   `freed_steps` and trace the candidate on them too. Repeat until none appear.
6. Any mismatch or `evaluation_failure` drops everything made and returns nothing.

**Writing a replacement** (no evaluation):

1. `replace_syntax`: a call node to the candidate, with the edges and (if `reads_arguments`) new param nodes as
   children, takes the cut root's place; the interior's nodes are erased.
2. For every row: `replace_records` takes the interior's records out, adds the param records and the call record
   (`steps = 1 + spent_steps`, owning the candidate's invocation), and returns what it took out. Nothing is destroyed
   inside the loop.
3. Import every candidate invocation into the main registry.
4. `propagate_steps` each row's difference `(1 + spent_steps) − freed_steps` from the row's own call site upward.
5. Drop the collected records. Rows that were about to die leave here.

**Inlining** `C` at call node `n` (precondition: `C` is mentioned only there, and each of its params occurs at most
once): `C`'s nodes move into the caller's body under `n`'s slot, params replaced by the argument nodes; unread
argument subtrees are erased. Per row: the callee invocation's non-param records move into the row, the subcalls
they own get the row as caller, the call record goes, unread argument records are collected then dropped. Steps drop
by one plus the unread arguments' steps.

**Extracting** a cut is the mirror image: the interior's nodes move into a new body with params at the edges; per row
a new invocation takes the interior's records. Steps rise by one per row, so the slack is tested first.

## Phases

Each phase ends green: `make run_tests`, and `make run_valgrind` whenever ownership changed. One commit per component
or small group. Unit tests mock every collaborator; integration tests wire real ones.

0. **Teardown.** Delete what the new representation replaces, with its tests: `node_position`, `node_position_pool`,
   `node_locator`, `node_replacer`, `node_substituter`, `node_pool`, `node_hasher`, `cut_inputs`, `cut_input_finder`,
   `cut_replacer`, `context_id`, the old `function_pool`, `tracing_evaluator`, `invocation`, the registry and its
   releaser. Keep `integer`, `type_table`, `debug_assert`.
1. **Types.** `type`, `type_descriptor`, `type_hasher`, `type_pool`, `type_table` on descriptors, `function_signature`.
2. **Syntax.** `node_id`, `node_id_maker`, `call_site` (forward-declared invocation), `function_definition`,
   `function_value`, `node`, `body`.
3. **Trace.** `record`, `invocation`, `invocation_releaser`, `invocation_registry` (ordered rows, import),
   `data_row_store`.
4. **Evaluation.** `evaluation_failure`, `charged_callable`, `primitive_definition_maker`, `tracing_evaluator`,
   `function_pool`, `function_definition_releaser`, `body_callable`, `body_definition_maker`,
   `function_value_applier`. Integration: arithmetic, a body calling a body, a test `map` over a body, references,
   budget exhaustion at every depth with no leak.
5. **Tracing functions.** `example`, `traced_call`, `example_tracer`, `model_tracer`.
6. **Reading cuts.** `cut`, `cut_region`, `cut_region_finder`, `cut_signature_finder`, `cut_row`, `cut_row_reader`,
   `mention_finder`.
7. **Preparing.** `cut_replacement`, `replacement_preparer`. Integration: fits, mismatch, budget, function output,
   cycle, a body running inside itself (the `twice` case), rows about to die.
8. **Writing.** `step_propagator`, `cut_syntax_replacer`, `cut_record_replacer`, `cut_replacer`. Integration: every
   invariant recounted after each replacement; chains of replacements; the `twice` case.
9. **Laws.** `call_inliner`, `cut_extractor`. Integration: extract then inline is the identity on syntax, records and
   slack; replace then inline equals the hand-built result.
10. **Docs.** Rewrite `docs/semantics-based-reduction.md` (Representation, Invocations, Evaluation, vocabulary) and
    `docs/open-questions.md`; update `CLAUDE.md` (layout, representation); fix the memory notes that mention
    positions; delete this file.

## Risks to watch while building

- **Values are copied** at every call and into every record. Tests use small values; note the requirement for cheap
  copies in the doc.
- **`record` and `invocation` refer to each other.** Forward-declare `invocation` in `record.hpp`; if the incomplete
  type bites, the rule allows the two to share a file.
- **Swap-remove in the registry** changes row order; nothing may rely on creation order except "new rows are appended
  during a prepare", which holds because nothing is destroyed then.
- **`propagate_steps` takes a signed difference** while `steps` and slack are unsigned: assert before subtracting.
- **Inline's precondition** (single mention) cannot be verified from rows alone; assert what can be (every row of the
  callee hangs at that node) and leave the rest to the caller until the search exists.
