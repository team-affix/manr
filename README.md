# manr

A symbolic expression reduction engine for AML (abstractive machine learning): given data, find the smallest
symbolic expression that reproduces it.

MANR reduces by **semantics-based reduction**: a fragment of the expression (a cut) may be replaced by any term that
computes the same outputs on the inputs that fragment actually sees while the expression is evaluated on the data.
Every state is a closed expression that fits the data; there are no free variables and no residual goals. A solver
built this way is a **Richter solver**. See `docs/semantics-based-reduction.md`.

The core operation is **cut replacement**. The search starts from the lookup piecewise over the data, whose arms are
helpers that each see only their own rows, and replaces cuts until nothing smaller agrees: a cut of the whole
piecewise is synthesis on all the data, a cut of one arm is synthesis on a subset of it, and a cut inside a helper
reduces that helper's syntax. The problem decomposes because equivalence is local.

Today there are four domains (`modules/integer`, `modules/boolean`, `modules/list`, `modules/text`) and one solver,
`solvers/richter`, with a greedy and an eager runtime. For example, from data alone:

```
model(x0) = add(multiply(2, x0), 3)
model(x0, x1) = if(less(x0, x1), x1, x0)
model(x0) = fold(add, 0, x0)
model(x0, x1, x2) = case(x0, true, f10, f5, x0, x1, x2)
f10(x0, x1, x2) = add(x1, x2)
f5(x0, x1, x2) = multiply(x1, x2)
```

## Build

Requires g++ with C++20 and the submodules (googletest, and Boost.Multiprecision with Boost.Config for
arbitrary-precision integers, all header-only):

```bash
git submodule update --init --recursive
```

Then:

```bash
make run_tests
```

The benchmark (composite problems solved end to end, checked on held-out inputs and against a reference size):

```bash
make run_benchmark
```

## Docs

- `docs/vision.md`: the goal.
- `docs/semantics-based-reduction.md`: the design.
- `docs/open-questions.md`: what is not decided yet.
