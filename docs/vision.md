# Vision: minimal models of data, in any domain

MANR exists to do one thing in every domain it can: take what is observed and reduce it to the smallest symbolic
expression that reproduces it. This is AML (abstractive machine learning): generalization as minimum description
length.

## The one requirement

Given a data set `D` of input/output pairs, find the smallest expression `M` such that `M(in) = out` for every pair in
`D`. Nothing else is required of `M`. What it does on inputs outside `D` is its generalization, and the only thing
that chooses it is smallness.

- **Smallest** means the fewest nodes over a fixed vocabulary of primitives. A model is better when it is shorter, so a
  model earns its size by explaining more.
- **Inputs and outputs are values of any domain**: numbers, tuples, lists, trees, graphs. An output can be a
  different kind of value than its input. Data never contains functions.

## Semantics, not syntax

MANR reduces by **semantics-based reduction** (`docs/semantics-based-reduction.md`). Every rewrite is judged by what
the expression computes on the data, never by its syntax alone:

> A term `t` can replace a cut `j` iff `t ≡ j (mod I_j)`, where `I_j` is the set of inputs seen at `j`.

There are no free variables, no holes and no residual goals. Every state the search holds is a closed expression that
already agrees with `D`, so the search never works in a region whose validity is still unknown.

## Domains we want

| Domain | Inputs | Outputs | A minimal model would be |
|---|---|---|---|
| Arithmetic | integers | integers | a formula, e.g. `2x + 1` |
| Polynomials | integer tuples | integers | a polynomial, or polynomials on regions |
| Sequences | indices | terms | a closed form or a recurrence |
| Lists and programs | lists | lists, numbers or Booleans | a program: map, filter, fold, sort |
| Logic | assignments | truth values | the smallest formula |
| Algebra | tuples of elements of an unknown structure | elements | the operation and its laws |
| Calculus | functions as expressions | derivatives, integrals, series | the operator as rules, or a closed form |
| Graphs | graphs | numbers, polynomials or graphs | an invariant as a formula or algorithm |

The machinery that decides whether a rewrite is sound is the same in all of them, and it lives in the core. A domain
adds vocabulary (primitives and what they compute), the laws of that vocabulary, and the few synthesizers that make it
fast (above all, solving for constants). See `docs/semantics-based-reduction.md`, "Core and domains".
