# Core implementation plan

Working plan for branch `feature/richter-core`. It covers the domain-free core without the search: representation,
evaluation and tracing, the budget, reading a cut, preparing and writing a replacement, and the two laws that move
syntax between bodies. This file is deleted when the work is done; the design doc is rewritten to match in the last
phase.

Out of scope, because their shape is not decided: the search, enumerating cuts, the enumerator, synthesizers (the
lookup synthesizer included), the printer, the size measure, manifests and runtimes.

## The design in one paragraph

A **body** is the syntax of one function: its parameter types and a tree of nodes with globally unique IDs. A
**definition** is a name, a type and a callable; a body's callable runs the evaluator on its body. Anything is run in
exactly one way: by calling a definition's callable, handing it the **record** being computed, the step counter and
the arguments. Running a body makes an **invocation**: one record per node (output, steps, the invocations made
there). A **candidate** is a definition. Reading a cut gives a **cut trace** (region, signature, rows); synthesis sees
only its examples. Preparing a replacement is read-only on the model: the candidate is called once per row, into the
scratch registry, giving the finished call record. Writing swaps the cut's interior for one call node and each row's
interior records for that call record. Inlining and extracting are mirror laws that move syntax and records between
bodies with no evaluation.

## Decisions

- **One way to run.** The tracer calls `definition->callable` like the evaluator and a higher-order primitive do. No
  one evaluates a body directly except its own callable, so a candidate may be any definition, a primitive included,
  and the charge for a call is made in one place.
- **The callable is handed the record it computes**, `std::any(record& owner, size_t& remaining_steps, const std::any*
  arguments)`, not a call site. A body's callable pushes the invocation it made into `owner.subcalls`. The tracer hands
  it a record of its own, which comes back as the finished call record.
- **Links are kept by the structure that has them.** `body` and `invocation` are passive stores, not value objects.
  `body` keeps parent links privately and is edited only through `insert_node`, `erase_node`, `replace_node`,
  `set_root`. `invocation` sets the site of every subcall when a record is placed (`place_record`, `attach_subcall`)
  and gives records up with `take_record`. No doer writes a parent link or a site.
- **A site is set when a record is placed**, never at birth, so evaluation takes no site and a traced invocation needs
  no node ID reserved for it.
- **Identity.** A function's syntax and rows are identified by its `body` object (`cut.body`, registry key,
  `invocation` callee, held by `std::shared_ptr`). A definition is how syntax mentions and calls it. `body_table`
  (was `function_pool`) maps a definition to its body, for syntax work only; it does not own. The maker inserts, the
  definition's deleter erases. The evaluator and the tracer never see it.
- **A body carries its parameter types**; a body definition's type is derived from its body by the maker, so the two
  cannot disagree. A definition holds its interned function type (`const type*`), so a reference node's type is free.
- **A reference is a node kind**: `node::reference {definition}` evaluates to a function value and costs no step.
- **A node never changes body and an ID is never reused.** Inline and extract make new nodes and re-key the records
  they move. A stale cut then fails loudly.
- **Inline works at any call node**: it copies, so the callee may be mentioned elsewhere. It refuses (`try_`) only what
  syntax shows: the callee is a primitive, or a param occurs twice.
- **No ranks.** A candidate that reaches the cut's body is refused when prepared (`mention_detector`).
- **Each data row stores its slack**, the counter left after its trace. Only `model_tracer` is given the budget, and
  no code adds one for a call outside `step_charger`.
- **A cut is read once.** `cut_reader` makes the `cut_trace` the search hands to synthesis and then to the preparer.
  It is stale after the next write.
- **No wiring object.** A candidate takes the edges left to right, then, if the cut holds a leaf, every argument of
  the body. Unread inputs go when the call is inlined.
- **Function values are never equal**, so a cut whose output is a function is never replaced: `value_comparer` says
  no, and no doer has a special case.
- **Steps differences are unsigned pairs** (`added`, `removed`).
- **Exceptions to the written rules, on purpose.** `std::function` for the erased callable and the type descriptor
  (erasure is the point; already in the code). `step_charger` and `body_invoker` are functors because `std::function`
  is their protocol. `record`, `function_value`, `function_definition`, `example` hold `std::any` or a callable, so
  they have no `operator<=>`. `record` names `invocation_releaser` (already so).
- **Naming**: no `check_` or `ensure_`. Prospective work is `try_`; a yes/no doer is a detector.

## Invariants (each gets a test, and a debug assert where cheap)

1. In a body, every node but the root has one parent, which lists it as a child (kept by `body`).
2. An invocation has one record per node of its body, no more.
3. `record.steps` = the drop in the counter while that node's callable ran. Param and reference records have 0.
4. A data row's slack = budget − (one call + the sum of `steps` over its root invocation's records).
5. A subcall's site names the invocation and node whose record owns it; a root's caller is null (kept by
   `invocation`).
6. The main registry holds exactly the invocations reachable from the data rows; the scratch registry is empty
   between operations.
7. `body_table` has an entry for exactly the live body definitions.
8. No body reaches itself through calls and references.
9. A node ID is in at most one body, ever.

## Value objects (`core/hpp/value_objects/`)

| Type | Fields |
|---|---|
| `type` | `std::variant<std::type_index, function_signature> content` (interned, compared by pointer) |
| `type_descriptor` | `equals`, `hash` (was `type`) |
| `function_signature` | `std::vector<const type*> parameter_types; const type* return_type` |
| `node_id` | `using node_id = size_t` |
| `node` | `std::variant<param{index}, call{std::shared_ptr<const function_definition>, std::vector<node_id> children}, reference{std::shared_ptr<const function_definition>}> content` |
| `function_definition` | `std::string name; const type* type; callable` |
| `function_value` | `std::shared_ptr<const function_definition> definition; std::vector<std::any> captured` |
| `call_site` | `invocation* caller; node_id node` |
| `record` | `std::any output; size_t steps; std::vector<std::unique_ptr<invocation, invocation_releaser>> subcalls` |
| `evaluation_failure` | `reason` (nested enum: `step_budget_exhausted`, `size_limit_exceeded`); thrown by value |
| `example` | `std::vector<std::any> inputs; std::any output` |
| `cut` | `body* body; node_id root; std::vector<node_id> frontier` |
| `cut_region` | `std::vector<node_id> interior; std::vector<node_id> edges; bool reads_arguments` |
| `cut_row` | `invocation* row; invocation* root; example seen; size_t freed_steps` |
| `cut_trace` | `cut; cut_region region; function_signature signature; std::vector<cut_row> rows` |
| `planted_call` | `node_id call_node; std::vector<node_id> param_nodes` |
| `replacement_row` | `invocation* row; record call_record; size_t freed_steps` |
| `cut_replacement` | move-only: `cut; cut_region region; std::shared_ptr<const function_definition> candidate; std::vector<replacement_row> rows` (outer rows before the rows found inside them) |

## Infrastructure (`core/hpp/infrastructure/`)

Passive stores:

| Store | Functions |
|---|---|
| `type_pool` | `intern(type)` (with `type_hasher`) |
| `type_table` | `insert(std::type_index, type_descriptor)`, `get` |
| `body` | made with its parameter types; `get_parameter_types`, `get_root`, `set_root`, `get_node`, `get_nodes`, `insert_node(id, node)`, `erase_node(id)`, `replace_node(old, new)` (puts `new` in `old`'s slot) |
| `body_table` | `insert(const function_definition*, body*)`, `get` (null for a primitive), `erase` |
| `invocation` | `get_callee`, `get_arguments`, `get_site`, `get_record`, `get_records`, `place_record(node, record)`, `take_record(node)`, `attach_subcall(node, owned)` |
| `invocation_registry` | `make_invocation(callee, arguments)`, `get_body_invocations(const body*)` (a vector, appended to, swap-removed), `import_invocation`, `erase_invocation` |
| `data_row_store` | `insert_data_row(root, slack)`, `get_slack(root)`, `set_slack(root, slack)` |

Deleters: `invocation_releaser` (registry), `function_definition_releaser` (body table).

Active infra, one verb each:

| Doer | Verb | Collaborators |
|---|---|---|
| `node_id_maker` | `make_node_id()` | — |
| `step_charger` (functor) | charge one step or throw, then run the wrapped callable | — |
| `primitive_definition_maker` | `make_primitive_definition(name, type, callable)` | — |
| `tracing_evaluator` | `evaluate(callee, arguments, remaining_steps)` → owned invocation | `IMakeInvocation` |
| `body_invoker` (functor) | evaluate its body, push the invocation into `owner.subcalls`, return the root's output | `IEvaluate` |
| `node_type_finder` | `find_type(body, node)` | — |
| `body_definition_maker` | `make_body_definition(name, body)` | `IEvaluate`, `IFindType`, `IInternType`, `IInsertBody` |
| `function_value_applier` | `apply_function_value(value, owner, remaining_steps, arguments)` | — |
| `value_comparer` | `compare_values(type, left, right)` | `IGetTypeDescriptor` |
| `example_tracer` | `try_trace(definition, seen, remaining_steps)` → the call record, or nothing | `ICompareValues` |
| `model_tracer` | `try_trace_model(definition, examples, step_budget = k_core_default_step_budget)` | `ITryTrace`, `IImportInvocation`, `IInsertDataRow` |
| `cut_region_finder` | `find_region(cut)` | — |
| `cut_signature_finder` | `find_signature(cut, region)` | `IFindType` |
| `cut_row_reader` | `read_rows(cut, region, invocations)` | — |
| `cut_reader` | `read_cut(cut)` → `cut_trace` | `IFindRegion`, `IFindSignature`, `IGetBodyInvocations`, `IReadRows` |
| `mention_detector` | `detect_mention(from, target)` | `IGetBody` |
| `replacement_preparer` | `try_prepare(trace, candidate)` → `std::optional<cut_replacement>` | `IDetectMention`, `IGetSlack`, `ITryTrace`, `IGetBodyInvocations` (scratch), `IReadRows` |
| `step_propagator` | `propagate_steps(from, added, removed)` | `IGetSlack`, `ISetSlack` |
| `cut_syntax_replacer` | `replace_syntax(cut, region, definition)` → `planted_call` | `IMakeNodeId` |
| `cut_record_replacer` | `replace_records(row, region, planted, call_record)` → the records taken out | — |
| `cut_replacer` | `replace_cut(replacement)` | `IReplaceSyntax`, `IReplaceRecords`, `IImportInvocation`, `IPropagateSteps` |
| `call_inliner` | `try_inline_call(body, call_node)` | `IGetBody`, `IMakeNodeId`, `IGetBodyInvocations`, `IPropagateSteps` |
| `cut_extractor` | `try_extract_cut(trace, name)` → the helper's definition, or nothing | `IGetSlack`, `IMakeNodeId`, `IMakeBodyDefinition`, `IReplaceSyntax`, `IReplaceRecords`, `IMakeInvocation` (main), `IPropagateSteps` |

No type depends on itself: the evaluator knows `IMakeInvocation` only and reaches callables through `std::function`.

## How the pieces work

**Evaluating.** `evaluate` makes an invocation and walks the body from its root. For a call: evaluate the children,
start a local record, note the counter, run `definition->callable(record, remaining_steps, values)`, set `steps` to
the drop and the output, then `place_record`. A param's record is its argument; a reference's is a function value.
`step_charger` wraps every definition's callable, so every call of every definition is charged. The evaluator is
wired to the scratch registry: everything new is scratch until imported.

**Tracing an example.** `try_trace` starts a record, calls the definition on the inputs under the counter, and
compares the output. A mismatch or an `evaluation_failure` returns nothing, and the record's destruction drops what
was made.

**Tracing the model.** One fresh counter per example. If every example traces, each record's invocation is imported
into the main registry and inserted as a data row with what is left of its counter.

**Reading a cut.** `find_region` walks from the cut's root to its frontier. `read_rows` turns each invocation of the
cut's body into a row: it climbs the sites to the root, and skips the row if a site on the way is a node of the
interior in an invocation of the cut's body, since that row will not exist afterwards. `freed_steps` is the sum of
`steps` over the interior's records.

**Preparing** (read-only on the model):

1. Refuse a candidate whose signature is not the trace's, or that reaches the cut's body.
2. One counter per root: its slack plus the `freed_steps` of its rows.
3. For each row, `try_trace` the candidate on what the row saw, under its root's counter. Then read the rows of the
   cut's body that appeared in the scratch registry: credit their `freed_steps` to the same counter and trace the
   candidate on them too, until none appear.
4. Any refusal returns nothing; everything made is dropped with the records that own it.

**Writing** (no evaluation):

1. `replace_syntax`: a new call node to the candidate, with the edges and (if `reads_arguments`) new param nodes as
   children, takes the cut root's slot; the interior is erased.
2. For each row, in order: `replace_records` takes the interior's records out, places the param records and the call
   record, and returns what it took. The call record's invocations are imported. `propagate_steps(row,
   call_record.steps, freed_steps)`.
3. The taken records are dropped after the loop; the rows that were skipped die here.

**Propagating.** From an invocation: the record at its site changes by the difference, then that record's invocation,
up to the root, whose slack changes.

**Extracting** a cut into a helper: refuse if a root lacks one step per row. Build the helper's body from copies of
the interior with new IDs, params at the edges, then the body's arguments if read. Make its definition.
`replace_syntax` with it. Per row: `replace_records` with a call record of the same output and `1 + freed_steps`,
make an invocation of the helper in the main registry from the taken records under their new IDs plus the param
records, `attach_subcall`, and propagate one added step.

**Inlining** a call is the mirror image: copies of the callee's nodes with new IDs take the call node's slot, each
param replaced by its argument node, unread argument subtrees erased. Per row: the callee invocation's records move
into the row under their new IDs, the call record and the unread arguments' records go, and one step plus the unread
arguments' steps are removed.

## Phases

Each phase ends green: `make run_tests`, and `make run_valgrind` whenever ownership changed. One commit per component
or small group. Unit tests mock every collaborator; integration tests wire real ones.

0. **Teardown.** Delete what the new representation replaces, with its tests: `node_position`, `node_position_pool`,
   `node_locator`, `node_replacer`, `node_substituter`, `node_pool`, `node_hasher`, `cut_inputs`, `cut_input_finder`,
   `cut_replacer`, `context_id`, `function_pool`, `tracing_evaluator`, `invocation`, the registry and its releaser.
   Keep `integer`, `type_table`, `debug_assert`.
1. **Types.** `type`, `type_descriptor`, `type_hasher`, `type_pool`, `type_table` on descriptors, `function_signature`.
2. **Syntax.** `node_id`, `node_id_maker`, `function_definition`, `function_value`, `node`, `body`, `node_type_finder`.
3. **Trace.** `call_site`, `record`, `invocation`, `invocation_releaser`, `invocation_registry`, `data_row_store`.
4. **Evaluation.** `evaluation_failure`, `step_charger`, `primitive_definition_maker`, `tracing_evaluator`,
   `body_table`, `function_definition_releaser`, `body_invoker`, `body_definition_maker`, `function_value_applier`.
   Integration: arithmetic, a body calling a body, a test `map` over a body, references, budget exhaustion at every
   depth with no leak.
5. **Tracing functions.** `example`, `value_comparer`, `example_tracer`, `model_tracer`.
6. **Reading cuts.** `cut`, `cut_region`, `cut_region_finder`, `cut_signature_finder`, `cut_row`, `cut_row_reader`,
   `cut_trace`, `cut_reader`, `mention_detector`.
7. **Preparing.** `replacement_row`, `cut_replacement`, `replacement_preparer`. Integration: fits, mismatch, budget,
   function output, a primitive as the candidate, cycle, a body running inside itself (the `twice` case), rows about
   to die.
8. **Writing.** `step_propagator`, `planted_call`, `cut_syntax_replacer`, `cut_record_replacer`, `cut_replacer`.
   Integration: every invariant recounted after each replacement; chains of replacements; the `twice` case.
9. **Laws.** `cut_extractor`, `call_inliner`. Integration: extract then inline is the identity up to node IDs on
   syntax, records and slack; replace then inline equals the hand-built result; inlining a callee mentioned twice.
10. **Docs.** Rewrite `docs/semantics-based-reduction.md` and `docs/open-questions.md`; update `CLAUDE.md` (layout,
    representation); fix the memory notes that mention positions; delete this file.

## Risks to watch while building

- **Values are copied** at every call and into every record. Note the requirement for cheap copies in the doc.
- **`record` and `invocation` refer to each other.** Forward-declare `invocation` in `record.hpp`; if the incomplete
  type bites, the rule allows the two to share a file.
- **Swap-remove in the registry** changes row order. The preparer relies only on "rows made during a prepare are
  appended", which holds because nothing is destroyed until it returns.
- **A primitive must be exception safe**: `evaluation_failure` passes through it.
- **The climb in `read_rows` and `propagate_steps`** is linear in call depth. Accepted; revisit if it shows.
