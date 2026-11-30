# Infrastructure Roles: Active and Passive

**Scope: non-test source only** (`core/`, `modules/`, `solvers/` and `bench/`, outside every `test/` directory). Tests
do not follow this rule. They have their own rules: `cpp-testing.md`, `cpp-testing-fixtures.md`, `cpp-testing-mocks.md`
and `cpp-testing-policy.md`.

Every infrastructure type has ONE job. It is either **active** or **passive**, never both.

**Scope.** This applies to every infrastructure type, wherever it lives: `core/hpp/infrastructure/`, every module's
`hpp/infrastructure/`, and `bench/hpp/infrastructure/`. Rules (`rules/`) and hypothesis sources (`hypotheses/`) keep
their fixed architectural shape instead (`detect`, `propose_hypotheses`; `docs/architecture.md`). Manifests are value
objects and runtimes are facades (`cpp-type-design.md`); neither is infrastructure.

## Active infra: the doer of one thing

An active infra DOES A THING. It is the doer of one verb.

- It is named for the doer of that verb: `normalizer`, `interpreter`, `parser`, `reducer`. Never the verb itself
  (`normalize`) and never a concept (`normal_forms`).
- It has exactly ONE public function, and that function is the verb: `normalizer::normalize(...)`,
  `parser::parse(...)`. Constructor and destructor aside, nothing else is public. The function may name the verb's
  object too, `<verb>_<object>`, and the doer is then named for both: `list_element_finder::find_elements`,
  `arith_literal_maker::make_literal`.
- A standard functor protocol is the one exception to the verb's spelling: a hasher or a comparer handed to a
  standard container or algorithm (`expr_hasher`, `poly_monomial_comparer`) has `operator()` as its single verb.
- Everything else it needs is a private helper or an injected collaborator.
- Make the verb AS CLEAR AS POSSIBLE: a plain, conventional programming verb a reader understands at once (`parse`,
  `evaluate`, `normalize`, `sort`, `merge`), never a confusing, invented or unconventional one (`transmogrify`,
  `reconcile_shape`, `canonicalize_ish`).
- If you struggle to find the precise verb, RECONSIDER THE ARCHITECTURE. A type whose job takes a long, compound,
  vague, confusing or unconventional name (`list_fold_body_candidate_screener_and_proposer`, `data_handler`) does more
  than one thing or the wrong thing. Do not settle for that name: split the type or rethink its job until one short,
  clear verb names it.

```cpp
// GOOD: the doer of one verb, one public function named for the verb
template<typename IFindLiteralValue, typename IMakeFunctor>
struct poly_normalizer {
    poly_normalizer(IFindLiteralValue& find_literal_value, IMakeFunctor& make_functor);
    const expr* normalize(const expr* e);
private:
    const expr* collect_terms(const expr* e);
    IFindLiteralValue& find_literal_value_;
    IMakeFunctor& make_functor_;
};

// BAD: a doer with several jobs (three public verbs)
struct prog_interpreter {
    std::optional<const expr*> evaluate_at(const expr* model, const expr* input);
    bool holds_at(const expr* condition, const expr* input);
    std::optional<const expr*> evaluate_with(const expr* e, const std::vector<const expr*>& env);
};
```

## Passive infra: a store

A passive infra HOLDS DATA, more or less a data store.

- It may have as many public functions as is reasonable, but each is a simple accessor or mutator:
  `weight_store::set_weight(i, w)`, `weight_store::get_weight(i)`.
- It NEVER holds domain logic: no searching, deciding, computing, or transforming. If a function does more than
  read or write the stored data, it belongs in an active infra that uses the store.
- Keep these structs VERY SIMPLE.
- An interning store is passive: find-or-insert is container semantics, like `std::unordered_set::insert`
  (`expr_pool::make_functor`). What a store may NOT do is reach for collaborators to build what it stores (intern a
  symbol, then make a functor): that is an active maker over the store (`arith_literal_maker` over
  `arith_literal_table`).

```cpp
// GOOD: a store with plain accessors and mutators
struct weight_store {
    void set_weight(size_t index, integer weight);
    const integer& get_weight(size_t index) const;
private:
    std::vector<integer> weights_;
};

// BAD: a store that also computes (domain logic in a passive infra)
struct weight_store {
    void set_weight(size_t index, integer weight);
    integer find_heaviest_path(size_t from, size_t to);   // a doer's job: move it to an active infra
};
```

## When the layout does not fit

If a part of the system cannot be laid out this way without violations, the design has not been thought through.
Do not bend the rule: keep iterating on the design (split the type, name the hidden doer, pull the logic out of the
store) until every infra is one doer with one verb or one simple store.
