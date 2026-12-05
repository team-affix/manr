# manr

A symbolic expression reduction engine for AML (abstractive machine learning): given data, find the smallest
symbolic expression that reproduces it.

MANR reduces by **semantics-based reduction**: a fragment of the expression (a cut) may be replaced by any term that
computes the same outputs on the inputs that fragment actually sees while the expression is evaluated on the data.
Every state is a closed expression that fits the data; there are no free variables and no residual goals. A solver
built this way is a **Richter solver**. See `docs/semantics-based-reduction.md`.

The repository is being rebuilt around this design. Today it holds the syntax side of the domain-free core: nodes,
bodies, positions, cuts and their inputs, and replacing a cut. Evaluation is being redesigned around the activation
graph. There is no search and no domain yet.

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

## Docs

- `docs/vision.md`: the goal.
- `docs/semantics-based-reduction.md`: the design.
- `docs/open-questions.md`: what is not decided yet.
